#pragma once

#include <cstddef>
#include <initializer_list>
#include <stdexcept>
#include <type_traits>
#include <utility>

#include "smart_pointers.hpp"

namespace smartptr {

// Низкоуровневая реализация динамического массива, управляющая сырой памятью.
template <typename T>
class DynamicArray {
public:
    // Конструктор по умолчанию
    DynamicArray() noexcept = default;

    // Конструктор, создающий массив заданного размера
    explicit DynamicArray(std::size_t size) : items_(new ShrdPtr<T>[size]), size_(size), capacity_(size) {}

    // Конструктор из списка инициализации
    DynamicArray(std::initializer_list<T> list) : DynamicArray(list.size()) {
        std::size_t i = 0;
        for (const auto& item : list) {
            items_[i++] = ShrdPtr<T>::make(item);
        }
    }

    // Деструктор
    ~DynamicArray() {
        delete[] items_;
    }

    // Конструктор копирования
    DynamicArray(const DynamicArray& other) : DynamicArray(other.size()) {
        // Явно копируем размер, так как делегирующий конструктор его не устанавливает.
        size_ = other.size_;
        for (std::size_t i = 0; i < size_; ++i) {
            items_[i] = other.items_[i];
        }
    }

    // Конструктор перемещения
    DynamicArray(DynamicArray&& other) noexcept
        : items_(other.items_), size_(other.size_), capacity_(other.capacity_) {
        other.items_ = nullptr;
        other.size_ = 0;
        other.capacity_ = 0;
    }

    // Копирующее присваивание
    DynamicArray& operator=(const DynamicArray& other) {
        if (this != &other) {
            DynamicArray temp(other);
            swap(temp);
        }
        return *this;
    }

    // Перемещающее присваивание
    DynamicArray& operator=(DynamicArray&& other) noexcept {
        if (this != &other) {
            // Просто обмениваемся ресурсами
            swap(other);
        }
        return *this;
    }

    // Доступ к элементу по индексу
    ShrdPtr<T> get(std::size_t index) const {
        if (index >= size_) {
            throw std::out_of_range("DynamicArray index out of range");
        }
        return items_[index];
    }

    // Извлекает элемент по индексу, заменяя его пустым указателем.
    // Возвращает извлеченный элемент.
    ShrdPtr<T> extract(std::size_t index) {
        if (index >= size_) {
            throw std::out_of_range("DynamicArray index out of range for extract");
        }
        ShrdPtr<T> extracted_item = std::move(items_[index]);
        items_[index].reset(); // Очищаем указатель в массиве
        return extracted_item;
    }
    // Возвращает количество элементов
    std::size_t size() const noexcept {
        return size_;
    }

    // Добавление существующего ShrdPtr в конец
    void append(const ShrdPtr<T>& item) {
        if (size_ == capacity_) {
            resize(capacity_ == 0 ? 1 : capacity_ * 2);
        }
        items_[size_++] = item;
    }

    // Добавление временного ShrdPtr в конец
    void append(ShrdPtr<T>&& item) {
        if (size_ == capacity_) {
            resize(capacity_ == 0 ? 1 : capacity_ * 2);
        }
        items_[size_++] = std::move(item);
    }

    // Полиморфное добавление в конец указателя
    // на объект дочернего типа U в последовательность типа T
    template <typename U, typename = std::enable_if_t<std::is_convertible_v<U*, T*>>>
    void append(const ShrdPtr<U>& ptr) {
        append(static_cast<ShrdPtr<T>>(ptr));
    }

    // Полиморфное добавление в конец временного объекта
    template <typename U, typename = std::enable_if_t<std::is_convertible_v<U*, T*>>>
    void append(ShrdPtr<U>&& ptr) {
        append(static_cast<ShrdPtr<T>>(std::move(ptr)));
    }

    // Вставка элемента по индексу
    void insert(std::size_t index, const ShrdPtr<T>& item) {
        if (index > size_) {
            throw std::out_of_range("DynamicArray insert index out of range");
        }
        if (size_ == capacity_) {
            resize(capacity_ == 0 ? 1 : capacity_ * 2);
        }
        for (std::size_t i = size_; i > index; --i) {
            items_[i] = std::move(items_[i - 1]);
        }
        items_[index] = item;
        ++size_;
    }
    // Вставка элемента по индексу для временных объектов
    void insert(std::size_t index, ShrdPtr<T>&& item) {
        if (index > size_) {
            throw std::out_of_range("DynamicArray insert index out of range");
        }
        if (size_ == capacity_) {
            resize(capacity_ == 0 ? 1 : capacity_ * 2);
        }
        for (std::size_t i = size_; i > index; --i) {
            items_[i] = std::move(items_[i - 1]);
        }
        items_[index] = std::move(item);
        ++size_;
    }

    // Полиморфное добавление по индексу указателя
    // на объект дочернего типа U в последовательность типа T
    template <typename U, typename = std::enable_if_t<std::is_convertible_v<U*, T*>>>
    void insert(std::size_t index, const ShrdPtr<U>& ptr) {
        insert(index, static_cast<ShrdPtr<T>>(ptr));
    }
    
    // Полиморфное добавление по индексу временного объекта
    template <typename U, typename = std::enable_if_t<std::is_convertible_v<U*, T*>>>
    void insert(std::size_t index, ShrdPtr<U>&& ptr) {
        insert(index, static_cast<ShrdPtr<T>>(std::move(ptr)));
    }

    // Удаление элемента по индексу
    void remove(std::size_t index) {
        if (index >= size_) {
            throw std::out_of_range("DynamicArray remove index out of range");
        }
        for (std::size_t i = index; i < size_ - 1; ++i) {
            items_[i] = std::move(items_[i + 1]);
        }
        --size_;
        items_[size_] = ShrdPtr<T>(); 
    }

    // Очистка массива
    void clear() noexcept {
        DynamicArray empty;
        swap(empty);
    }

private:
    // Обмен содержимым с другим массивом
    void swap(DynamicArray& other) noexcept {
        std::swap(items_, other.items_);
        std::swap(size_, other.size_);
        std::swap(capacity_, other.capacity_);
    }

    // Изменение вместимости массива с перераспределением памяти
    void resize(std::size_t new_capacity) {
        ShrdPtr<T>* new_items = new ShrdPtr<T>[new_capacity];
        for (std::size_t i = 0; i < size_; ++i) {
            new_items[i] = std::move(items_[i]);
        }
        delete[] items_;
        items_ = new_items;
        capacity_ = new_capacity;
    }

    ShrdPtr<T>* items_{nullptr};
    std::size_t size_{0};
    std::size_t capacity_{0};
};

}  