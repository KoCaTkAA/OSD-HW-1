#pragma once

#include <cstddef>
#include <stdexcept>
#include <type_traits>
#include <unordered_map>
#include <utility>

// Основное пространство имен для реализации умных указателей
namespace smartptr {


// Пространство имен для внутренних деталей реализации
namespace detail {

// Управляющий блок
struct StorageControlBlock {
    void* ptr{nullptr};                 // адрес фактического объекта
    std::size_t ref_count{0};           // счетчик ссылок
    void (*deleter)(void*){nullptr};    // функция удаления
    std::size_t object_size{0};         // размер объекта
};

// Создание хранилища
inline std::unordered_map<void*, StorageControlBlock*>& centralized_storage() {
    static std::unordered_map<void*, StorageControlBlock*> storage;
    return storage;
}

// Создание нового управляющего блока и сохранение его в хранилище
template <typename U, typename... Args>
StorageControlBlock* create_centralized_entry(Args&&... args) {
    U* object = new U(std::forward<Args>(args)...);
    StorageControlBlock* block = new StorageControlBlock{
        object,
        1,
        [](void* raw) { delete static_cast<U*>(raw); },
        sizeof(U)};
    centralized_storage()[object] = block;
    return block;
}

// Увеличение счетчика ссылок
inline StorageControlBlock* retain(StorageControlBlock* block) {
    if (block) {
        ++block->ref_count;
    }
    return block;
}

// Уменьшение счетчика ссылок
inline void release(StorageControlBlock* block) {
    if (!block) {
        return;
    }
    if (--block->ref_count == 0) {
        centralized_storage().erase(block->ptr);
        if (block->deleter) {
            block->deleter(block->ptr);
        }
        delete block;
    }
}


// Управляющий блок для децентрализованной модели (ShrdPtr).
struct SharedControlBlock {
    void* ptr{nullptr};
    std::size_t ref_count{0};
    void (*deleter)(void*){nullptr};
    std::size_t object_size{0};
};

// Создает объект и его управляющий блок.
template <typename U, typename... Args>
SharedControlBlock* make_shared_block(Args&&... args) {
    U* object = new U(std::forward<Args>(args)...);
    SharedControlBlock* block = new SharedControlBlock{
        object,
        1,
        [](void* raw) { delete static_cast<U*>(raw); },
        sizeof(U)};
    return block;
}

// Создает управляющий блок для существующего сырого указателя.
template <typename U>
SharedControlBlock* make_shared_block_from_raw(U* raw) {
    if (!raw) {
        return nullptr;
    }
    SharedControlBlock* block = new SharedControlBlock{
        raw,
        1,
        [](void* value) { delete static_cast<U*>(value); },
        sizeof(U)};
    return block;
}

// Увеличивает счетчик ссылок для ShrdPtr
inline SharedControlBlock* retain(SharedControlBlock* block) {
    if (block) {
        ++block->ref_count;
    }
    return block;
}

// Уменьшает счетчик ссылок для ShrdPtr
inline void release(SharedControlBlock* block) {
    if (!block) {
        return;
    }
    if (--block->ref_count == 0) {
        if (block->deleter) {
            block->deleter(block->ptr);
        }
        delete block;
    }
}

} 

// Реализация умного указателя с разделяемым владением,
// использующая централизованное хранилище для отслеживания всех управляемых объектов
template <typename T>
class SmrtPtr {
public:
    using element_type = T;

    // Конструктор по умолчанию
    SmrtPtr() noexcept = default;

    // Копирующий конструктор
    SmrtPtr(const SmrtPtr& other) noexcept
        : control_(detail::retain(other.control_)),
          ptr_(other.ptr_) {}

    //  Перемещающий конструктор
    SmrtPtr(SmrtPtr&& other) noexcept
        : control_(other.control_), ptr_(other.ptr_) {
        other.control_ = nullptr;
        other.ptr_ = nullptr;
    }

    // Создает копию из указателя на дочерний тип
    template <typename U, typename = std::enable_if_t<std::is_convertible_v<U*, T*>>>
    SmrtPtr(const SmrtPtr<U>& other) noexcept
        : control_(detail::retain(other.control_)),
          ptr_(other.ptr_ ? static_cast<T*>(other.ptr_) : nullptr) {}

    // Перемещает владение от указателя на дочерний тип
    template <typename U, typename = std::enable_if_t<std::is_convertible_v<U*, T*>>>
    SmrtPtr(SmrtPtr<U>&& other) noexcept
        : control_(other.control_), ptr_(other.ptr_ ? static_cast<T*>(other.ptr_) : nullptr) {
        other.control_ = nullptr;
        other.ptr_ = nullptr;
    }

    // Создает объект типа T и оборачивает его в SmrtPtr, регистрируя в центральном хранилище
    template <typename... Args>
    static SmrtPtr make(Args&&... args) {
        SmrtPtr result;
        auto* block = detail::create_centralized_entry<T>(std::forward<Args>(args)...);
        result.control_ = block;
        result.ptr_ = static_cast<T*>(block->ptr);
        return result;
    }

    // Создает объект дочернего типа U и оборачивает его в SmrtPtr базового типа T для полиморфного использования
    template <typename U, typename... Args, typename = std::enable_if_t<std::is_convertible_v<U*, T*>>>
    static SmrtPtr make_as(Args&&... args) {
        SmrtPtr result;
        auto* block = detail::create_centralized_entry<U>(std::forward<Args>(args)...);
        result.control_ = block;
        result.ptr_ = static_cast<T*>(block->ptr);
        return result;
    }

    // Создание SmrtPtr из обычного указателя
    explicit SmrtPtr(T* raw) {
        if (!raw) {
            return;
        }
        auto& storage = detail::centralized_storage();
        auto it = storage.find(raw);
        if (it != storage.end()) {
            control_ = detail::retain(it->second);
            ptr_ = static_cast<T*>(control_->ptr);
            return;
        }
        auto* block = new detail::StorageControlBlock{
            raw,
            1,
            [](void* value) { delete static_cast<T*>(value); },
            sizeof(T)};
        control_ = block;
        ptr_ = static_cast<T*>(block->ptr);
        storage[block->ptr] = block;
    }

    // Деструктор
    ~SmrtPtr() {
        reset();
    }

    // Копирующее присваивание
    SmrtPtr& operator=(const SmrtPtr& other) noexcept {
        if (this == &other) {
            return *this;
        }
        reset();
        control_ = detail::retain(other.control_);
        ptr_ = other.ptr_;
        return *this;
    }

    // Перемещающее присваивание
    SmrtPtr& operator=(SmrtPtr&& other) noexcept {
        if (this == &other) {
            return *this;
        }
        reset();
        control_ = other.control_;
        ptr_ = other.ptr_;
        other.control_ = nullptr;
        other.ptr_ = nullptr;
        return *this;
    }

    // Полиморфное копирующее присваивание
    template <typename U, typename = std::enable_if_t<std::is_convertible_v<U*, T*>>>
    SmrtPtr& operator=(const SmrtPtr<U>& other) noexcept {
        reset();
        control_ = detail::retain(other.control_);
        ptr_ = other.ptr_ ? static_cast<T*>(other.ptr_) : nullptr;
        return *this;
    }

    // Полиморфное перемещающее присваивание
    template <typename U, typename = std::enable_if_t<std::is_convertible_v<U*, T*>>>
    SmrtPtr& operator=(SmrtPtr<U>&& other) noexcept {
        reset();
        control_ = other.control_;
        ptr_ = other.ptr_ ? static_cast<T*>(other.ptr_) : nullptr;
        other.control_ = nullptr;
        other.ptr_ = nullptr;
        return *this;
    }

    // Возвращает сырой указатель на управляемый объект.
    T* get() const noexcept {
        return ptr_;
    }

    // Разыменовывает указатель для доступа к объекту.
    T& operator*() const {
        if (!ptr_) {
            throw std::runtime_error("Dereferencing null SmrtPtr");
        }
        return *ptr_;
    }

    // Предоставляет доступ к членам управляемого объекта.
    T* operator->() const {
        if (!ptr_) {
            throw std::runtime_error("Accessing null SmrtPtr");
        }
        return ptr_;
    }

    // Проверяет, является ли указатель непустым.
    explicit operator bool() const noexcept {
        return ptr_ != nullptr;
    }

    // Возвращает текущее количество владельцев объекта.
    std::size_t use_count() const noexcept {
        return control_ ? control_->ref_count : 0;
    }

    // Удаление указателя
    void reset() noexcept {
        detail::release(control_);
        control_ = nullptr;
        ptr_ = nullptr;
    }

    // Обменивает содержимое с другим указателем.
    void swap(SmrtPtr& other) noexcept {
        std::swap(control_, other.control_);
        std::swap(ptr_, other.ptr_);
    }

private:
    template <typename U>
    friend class SmrtPtr;

    detail::StorageControlBlock* control_{nullptr};
    T* ptr_{nullptr};
};

// Реализация умного указателя с уникальным владением
// Гарантирует, что у объекта есть только один владелец. Копирование запрещено, владение передается с помощью семантики перемещения.
template <typename T>
class UnqPtr {
public:
    using element_type = T;

    // Конструктор по умолчанию
    UnqPtr() noexcept = default;

    // Создает указатель, принимая владение сырым указателем
    explicit UnqPtr(T* raw) noexcept : ptr_(raw) {}

    //  Перемещающий конструктор
    UnqPtr(UnqPtr&& other) noexcept : ptr_(other.release()) {}

    // Перемещает владение от указателя на дочерний тип
    template <typename U, typename = std::enable_if_t<std::is_convertible_v<U*, T*>>>
    UnqPtr(UnqPtr<U>&& other) noexcept : ptr_(other.release()) {}

    // Деструктор
    ~UnqPtr() {
        reset();
    }

    // Перемещающее присваивание
    UnqPtr& operator=(UnqPtr&& other) noexcept {
        reset(other.release());
        return *this;
    }

    // Полиморфное перемещающее присваивание
    template <typename U, typename = std::enable_if_t<std::is_convertible_v<U*, T*>>>
    UnqPtr& operator=(UnqPtr<U>&& other) noexcept {
        reset(other.release());
        return *this;
    }

    // Копирование запрещено для обеспечения уникальности владения.
    UnqPtr(const UnqPtr&) = delete;
    UnqPtr& operator=(const UnqPtr&) = delete;

    // Возвращает сырой указатель на управляемый объект.
    T* get() const noexcept {
        return ptr_;
    }

    // Разыменовывает указатель для доступа к объекту.
    T& operator*() const {
        if (!ptr_) {
            throw std::runtime_error("Dereferencing null UnqPtr");
        }
        return *ptr_;
    }

    // Предоставляет доступ к членам управляемого объекта.
    T* operator->() const {
        if (!ptr_) {
            throw std::runtime_error("Accessing null UnqPtr");
        }
        return ptr_;
    }

    // Проверяет, является ли указатель непустым.
    explicit operator bool() const noexcept {
        return ptr_ != nullptr;
    }

    // Освобождает владение объектом, не удаляя его, и возвращает сырой указатель.
    T* release() noexcept {
        T* old = ptr_;
        ptr_ = nullptr;
        return old;
    }

    // Уничтожает текущий объект и берет владение новым.
    void reset(T* raw = nullptr) noexcept {
        if (ptr_ != raw) {
            delete ptr_;
            ptr_ = raw;
        }
    }

    // Обменивает содержимое с другим указателем.
    void swap(UnqPtr& other) noexcept {
        std::swap(ptr_, other.ptr_);
    }

private:
    template <typename U>
    friend class UnqPtr;

    T* ptr_{nullptr};
};


// Реализация умного указателя с разделяемым владением
// Использует децентрализованную модель: каждый управляемый объект имеет свой собственный
// управляющий блок со счетчиком ссылок.
template <typename T>
class ShrdPtr {
public:
    using element_type = T;

    // Создает пустой указатель.
    ShrdPtr() noexcept = default;

    // Создает копию указателя, увеличивая счетчик ссылок.
    ShrdPtr(const ShrdPtr& other) noexcept
        : control_(detail::retain(other.control_)),
          ptr_(other.ptr_) {}

    // Перемещает владение от другого указателя, оставляя его пустым.
    ShrdPtr(ShrdPtr&& other) noexcept
        : control_(other.control_), ptr_(other.ptr_) {
        other.control_ = nullptr;
        other.ptr_ = nullptr;
    }

    // Создает объект типа T и оборачивает его в ShrdPtr.
    template <typename... Args>
    static ShrdPtr make(Args&&... args) {
        ShrdPtr result;
        auto* block = detail::make_shared_block<T>(std::forward<Args>(args)...);
        result.control_ = block;
        result.ptr_ = static_cast<T*>(block->ptr);
        return result;
    }

    // Создает указатель из сырого указателя, создавая для него новый управляющий блок.
    explicit ShrdPtr(T* raw) {
        if (!raw) {
            return;
        }
        control_ = detail::make_shared_block_from_raw<T>(raw);
        ptr_ = raw;
    }

    // Создает указатель, забирая владение у UnqPtr.
    template <typename U, typename = std::enable_if_t<std::is_convertible_v<U*, T*>>>
    explicit ShrdPtr(UnqPtr<U>&& unique) {
        U* raw = unique.release();
        if (!raw) {
            return;
        }
        control_ = detail::make_shared_block_from_raw<U>(raw);
        ptr_ = static_cast<T*>(raw);
    }

    // Создает копию из указателя на дочерний тип.
    template <typename U, typename = std::enable_if_t<std::is_convertible_v<U*, T*>>>
    ShrdPtr(const ShrdPtr<U>& other) noexcept
        : control_(detail::retain(other.control_)),
          ptr_(other.ptr_ ? static_cast<T*>(other.ptr_) : nullptr) {}

    // Перемещает владение от указателя на дочерний тип.
    template <typename U, typename = std::enable_if_t<std::is_convertible_v<U*, T*>>>
    ShrdPtr(ShrdPtr<U>&& other) noexcept
        : control_(other.control_),
          ptr_(other.ptr_ ? static_cast<T*>(other.ptr_) : nullptr) {
        other.control_ = nullptr;
        other.ptr_ = nullptr;
    }

    // Деструктор
    ~ShrdPtr() {
        reset();
    }

    // Копирующее присваивание
    ShrdPtr& operator=(const ShrdPtr& other) noexcept {
        if (this == &other) {
            return *this;
        }
        reset();
        control_ = detail::retain(other.control_);
        ptr_ = other.ptr_;
        return *this;
    }

    // Перемещающее присваивание
    ShrdPtr& operator=(ShrdPtr&& other) noexcept {
        if (this == &other) {
            return *this;
        }
        reset();
        control_ = other.control_;
        ptr_ = other.ptr_;
        other.control_ = nullptr;
        other.ptr_ = nullptr;
        return *this;
    }

    // Заменяет управляемый объект копией указателя на дочерний тип.
    template <typename U, typename = std::enable_if_t<std::is_convertible_v<U*, T*>>>
    ShrdPtr& operator=(const ShrdPtr<U>& other) noexcept {
        reset();
        control_ = detail::retain(other.control_);
        ptr_ = other.ptr_ ? static_cast<T*>(other.ptr_) : nullptr;
        return *this;
    }

    // Заменяет управляемый объект, перемещая владение от указателя на дочерний тип.
    template <typename U, typename = std::enable_if_t<std::is_convertible_v<U*, T*>>>
    ShrdPtr& operator=(ShrdPtr<U>&& other) noexcept {
        reset();
        control_ = other.control_;
        ptr_ = other.ptr_ ? static_cast<T*>(other.ptr_) : nullptr;
        other.control_ = nullptr;
        other.ptr_ = nullptr;
        return *this;
    }

    // Заменяет управляемый объект, забирая владение у UnqPtr.
    template <typename U, typename = std::enable_if_t<std::is_convertible_v<U*, T*>>>
    ShrdPtr& operator=(UnqPtr<U>&& unique) {
        reset();
        U* raw = unique.release();
        if (!raw) {
            return *this;
        }
        control_ = detail::make_shared_block_from_raw<U>(raw);
        ptr_ = static_cast<T*>(raw);
        return *this;
    }

    // Возвращает сырой указатель на управляемый объект.
    T* get() const noexcept {
        return ptr_;
    }

    // Разыменовывает указатель для доступа к объекту.
    T& operator*() const {
        if (!ptr_) {
            throw std::runtime_error("Dereferencing null ShrdPtr");
        }
        return *ptr_;
    }

    // Предоставляет доступ к членам управляемого объекта.
    T* operator->() const {
        if (!ptr_) {
            throw std::runtime_error("Accessing null ShrdPtr");
        }
        return ptr_;
    }

    // Проверяет, является ли указатель непустым.
    explicit operator bool() const noexcept {
        return ptr_ != nullptr;
    }

    // Возвращает текущее количество владельцев объекта.
    std::size_t use_count() const noexcept {
        return control_ ? control_->ref_count : 0;
    }

    // Освобождает владение объектом, делая указатель пустым.
    void reset() noexcept {
        detail::release(control_);
        control_ = nullptr;
        ptr_ = nullptr;
    }

    // Обменивает содержимое с другим указателем.
    void swap(ShrdPtr& other) noexcept {
        std::swap(control_, other.control_);
        std::swap(ptr_, other.ptr_);
    }

    // Специальный метод для MemorySpan::Get.
    // Отпускает сырой указатель, если мы единственный владелец.
    T* release_for_unique() noexcept {
        if (use_count() == 1) {
            control_->deleter = nullptr; // Предотвращаем удаление объекта
            T* raw = ptr_;
            control_ = nullptr; // Обнуляем указатели, но не вызываем release()
            ptr_ = nullptr;
            return raw;
        }
        return nullptr;
    }

private:
    template <typename U>
    friend class ShrdPtr;

    detail::SharedControlBlock* control_{nullptr};
    T* ptr_{nullptr};
};

// Свободная функция для обмена содержимым двух UnqPtr.
template <typename T>
void swap(UnqPtr<T>& lhs, UnqPtr<T>& rhs) noexcept {
    lhs.swap(rhs);
}

// Свободная функция для обмена содержимым двух ShrdPtr.
template <typename T>
void swap(ShrdPtr<T>& lhs, ShrdPtr<T>& rhs) noexcept {
    lhs.swap(rhs);
}

// Свободная функция для обмена содержимым двух SmrtPtr.
template <typename T>
void swap(SmrtPtr<T>& lhs, SmrtPtr<T>& rhs) noexcept {
    lhs.swap(rhs);
}

// --- Операторы сравнения с nullptr ---

// Для SmrtPtr
template <typename T>
bool operator==(const SmrtPtr<T>& p, std::nullptr_t) noexcept {
    return !p;
}
template <typename T>
bool operator==(std::nullptr_t, const SmrtPtr<T>& p) noexcept {
    return !p;
}
template <typename T>
bool operator!=(const SmrtPtr<T>& p, std::nullptr_t) noexcept {
    return static_cast<bool>(p);
}
template <typename T>
bool operator!=(std::nullptr_t, const SmrtPtr<T>& p) noexcept {
    return static_cast<bool>(p);
}

// Для UnqPtr
template <typename T>
bool operator==(const UnqPtr<T>& p, std::nullptr_t) noexcept {
    return !p;
}
template <typename T>
bool operator==(std::nullptr_t, const UnqPtr<T>& p) noexcept {
    return !p;
}
template <typename T>
bool operator!=(const UnqPtr<T>& p, std::nullptr_t) noexcept {
    return static_cast<bool>(p);
}
template <typename T>
bool operator!=(std::nullptr_t, const UnqPtr<T>& p) noexcept {
    return static_cast<bool>(p);
}

// Для ShrdPtr
template <typename T>
bool operator==(const ShrdPtr<T>& p, std::nullptr_t) noexcept {
    return !p;
}
template <typename T>
bool operator==(std::nullptr_t, const ShrdPtr<T>& p) noexcept {
    return !p;
}
template <typename T>
bool operator!=(const ShrdPtr<T>& p, std::nullptr_t) noexcept {
    return static_cast<bool>(p);
}
template <typename T>
bool operator!=(std::nullptr_t, const ShrdPtr<T>& p) noexcept {
    return static_cast<bool>(p);
}

}
