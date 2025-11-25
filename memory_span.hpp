#pragma once

#include <cstddef>
#include <initializer_list>
#include <stdexcept>
#include <utility>

#include "dynamic_array.hpp"
#include "ms_ptr.hpp"
#include "smart_pointers.hpp"

namespace smartptr {

/*
 * MemorySpan хранит объекты и предоставляет к ним доступ через:
 * - ShrdPtr<T> Copy(size_t): для получения разделяемой копии
 * - UnqPtr<T> Get(size_t): для получения уникального владения (деструктивно)
 * - MsPtr<T> Locate(size_t): для получения указателя с безопасной арифметикой
 */
template <typename T>
class MemorySpan {
public:
    // Конструктор по умолчанию
    MemorySpan() = default;

    // Конструктор из списка инициализации
    MemorySpan(std::initializer_list<T> values) : data_(values) {}

    // Возвращает количество элементов
    std::size_t size() const noexcept {
        return data_.size();
    }

    // Проверяет, пуста ли коллекция
    bool empty() const noexcept {
        return data_.size() == 0;
    }

    // Добавление элемента в конец
    void append(const T& value) {
        data_.append(ShrdPtr<T>::make(value));
    }

    // Возвращает разделяемый указатель на элемент, не меняя состояние коллекции
    ShrdPtr<T> Copy(std::size_t index) const {
        return data_.get(index);
    }

    // Извлекает элемент из коллекции, передавая уникальное владение
    UnqPtr<T> Get(std::size_t index) {
        // Сначала получаем указатель для проверки, не меняя состояние.
        ShrdPtr<T> ptr = data_.get(index);
        if (!ptr) {
            return UnqPtr<T>();
        }
        if (ptr.use_count() != 2) {
            throw std::runtime_error("Cannot get unique ownership: object is shared.");
        }

        data_.remove(index);

        T* raw = ptr.release_for_unique();
        return UnqPtr<T>(raw);
    }

    // Возвращает MsPtr, указывающий на элемент по индексу.
    MsPtr<T> Locate(std::size_t index) {
        if (index >= size()) {
            throw std::out_of_range("MemorySpan index out of range for Locate.");
        }
        return MsPtr<T>(this, index);
    }

private:
    friend class MsPtr<T>;

    // Внутренний метод для доступа к элементу из MsPtr
    T& get_ref_at(std::size_t index) const {
        return *data_.get(index);
    }

    DynamicArray<T> data_;
};

// Реализация методов MsPtr, которым нужно знать о MemorySpan
template <typename T>
typename MsPtr<T>::reference MsPtr<T>::operator*() const {
    if (index_ >= span_->size()) {
        throw std::out_of_range("Cannot dereference MsPtr at or beyond end of span.");
    }
    return span_->get_ref_at(index_);
}

template <typename T>
typename MsPtr<T>::pointer MsPtr<T>::operator->() const {
    if (index_ >= span_->size()) {
        throw std::out_of_range("Cannot dereference MsPtr at or beyond end of span.");
    }
    return &(span_->get_ref_at(index_));
}

template <typename T>
void MsPtr<T>::check_bounds(std::size_t index) const {
    // Индекс может быть равен size() для итератора end()
    if (index > span_->size()) {
        throw std::out_of_range("MsPtr is out of bounds.");
    }
}

} // namespace smartptr