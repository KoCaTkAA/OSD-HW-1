#pragma once

#include <cstddef>
#include <initializer_list>
#include <stdexcept>
#include <type_traits>
#include <utility>

#include "dynamic_array.hpp"
#include "sequence.hpp"

namespace smartptr {

template <typename T> class ArraySequence final : public Sequence<T> {
public:
    // Конструктор по умолчанию
    ArraySequence() = default;

    // Конструктор из списка инициализации
    ArraySequence(std::initializer_list<T> values) : data_(values) {}

    // Возвращает количество элементов
    std::size_t size() const noexcept override {
        return data_.size();
    }

    // Проверяет, пуста ли последовательность
    bool empty() const noexcept override {
        return data_.size() == 0;
    }

    // Доступ к элементу по индексу
    ShrdPtr<T> at(std::size_t index) override {
        return data_.get(index);
    }

    // Доступ к первому элементу
    ShrdPtr<T> front() override {
        return data_.get(0);
    }

    // Доступ к последнему элементу
    ShrdPtr<T> back() override {
        return data_.get(size() - 1);
    }

    // Добавление элемента в конец
    void append(const ShrdPtr<T>& ptr) override {
        data_.append(ptr);
    }

    // Полиморфное добавление в конец указателя
    // на объект дочернего типа U в последовательность типа T
    template <typename U, typename = std::enable_if_t<std::is_convertible_v<U*, T*>>>
    void append(const ShrdPtr<U>& ptr) {
        data_.append(ptr);
    }

    // Полиморфное добавление в конец временного объекта
    template <typename U, typename = std::enable_if_t<std::is_convertible_v<U*, T*>>>
    void append(ShrdPtr<U>&& ptr) {
        data_.append(std::move(ptr));
    }

    // Добавление элемента в начало
    void prepend(const ShrdPtr<T>& ptr) override {
        data_.insert(0, ptr);
    }

    // Полиморфное добавление в начало указателя
    // на объект дочернего типа U в последовательность типа T
    template <typename U, typename = std::enable_if_t<std::is_convertible_v<U*, T*>>>
    void prepend(const ShrdPtr<U>& ptr) {
        data_.insert(0, ptr);
    }

    // Полиморфное добавление в начало временного объекта
    template <typename U, typename = std::enable_if_t<std::is_convertible_v<U*, T*>>>
    void prepend(ShrdPtr<U>&& ptr) {
        data_.insert(0, std::move(ptr));
    }

    // Вставка элемента по индексу
    void insert(std::size_t index, const ShrdPtr<T>& ptr) override {
        data_.insert(index, ptr);
    }

    // Вставка элемента по индексу указателя
    // на объект дочернего типа U в последовательность типа T
    template <typename U, typename = std::enable_if_t<std::is_convertible_v<U*, T*>>>
    void insert(std::size_t index, const ShrdPtr<U>& ptr) {
        data_.insert(index, ptr);
    }

    // Полиморфная вставка по индексу временного объекта
    template <typename U, typename = std::enable_if_t<std::is_convertible_v<U*, T*>>>
    void insert(std::size_t index, ShrdPtr<U>&& ptr) {
        data_.insert(index, std::move(ptr));
    }

    // Очистка последовательности
    void clear() override {
        data_.clear();
    }

    // Создание полной копии
    ShrdPtr<Sequence<T>> clone() const override {
        auto new_sequence = ShrdPtr<ArraySequence<T>>::make();
        new_sequence->data_ = this->data_;
        return new_sequence;
    }

    // Создание подпоследовательности
    ShrdPtr<Sequence<T>> sub_sequence(std::size_t start, std::size_t end) const override {
        if (start > end || end >= size()) {
            throw std::out_of_range("ArraySequence subsequence range invalid");
        }
        auto result = ShrdPtr<ArraySequence<T>>::make();
        for (std::size_t i = start; i <= end; ++i) {
            result->data_.append(data_.get(i));
        }
        return result;
    }

private:
    DynamicArray<T> data_;
};

}  // namespace smartptr
