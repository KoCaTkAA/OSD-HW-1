#pragma once

#include <cstddef>
#include <iterator>
#include <stdexcept>

namespace smartptr {

template <typename T>
class MemorySpan;


// MsPtr реализует безопасную арифметику указателей. Он привязан к конкретному
// экземпляру MemorySpan и не может выйти за его пределы.
template <typename T>
class MsPtr {
public:
    using iterator_category = std::random_access_iterator_tag;
    using value_type = T;
    using difference_type = std::ptrdiff_t;
    using pointer = T*;
    using reference = T&;

    // Конструктор
    MsPtr(MemorySpan<T>* span, std::size_t index) : span_(span), index_(index) {
        if (!span) {
            throw std::invalid_argument("MsPtr cannot be created with a null span.");
        }
    }

    // Операторы разыменования
    reference operator*() const;
    pointer operator->() const;

    // Операторы инкремента и декремента
    MsPtr& operator++() { // Префиксный
        check_bounds(index_ + 1);
        ++index_;
        return *this;
    }

    MsPtr operator++(int) { // Постфиксный
        MsPtr temp = *this;
        ++(*this);
        return temp;
    }

    MsPtr& operator--() { // Префиксный
        check_bounds(index_ - 1);
        --index_;
        return *this;
    }

    MsPtr operator--(int) { // Постфиксный
        MsPtr temp = *this;
        --(*this);
        return temp;
    }

    // Арифметика указателей
    MsPtr& operator+=(difference_type offset) {
        check_bounds(index_ + offset);
        index_ += offset;
        return *this;
    }

    MsPtr operator+(difference_type offset) const {
        MsPtr temp = *this;
        return temp += offset;
    }

    MsPtr& operator-=(difference_type offset) {
        return *this += -offset;
    }

    MsPtr operator-(difference_type offset) const {
        MsPtr temp = *this;
        return temp -= offset;
    }

    // Вычисляет расстояние между двумя указателями
    difference_type operator-(const MsPtr& other) const {
        if (span_ != other.span_) {
            throw std::runtime_error("Cannot subtract MsPtr from different MemorySpans.");
        }
        return static_cast<difference_type>(index_) - static_cast<difference_type>(other.index_);
    }

    // Операторы сравнения
    bool operator==(const MsPtr& other) const { return span_ == other.span_ && index_ == other.index_; }
    bool operator!=(const MsPtr& other) const { return !(*this == other); }
    bool operator<(const MsPtr& other) const { return index_ < other.index_; }
    bool operator>(const MsPtr& other) const { return index_ > other.index_; }
    bool operator<=(const MsPtr& other) const { return index_ <= other.index_; }
    bool operator>=(const MsPtr& other) const { return index_ >= other.index_; }

private:
    friend class MemorySpan<T>;

    // Проверка, что индекс не выходит за границы
    void check_bounds(std::size_t index) const;

    MemorySpan<T>* span_;
    std::size_t index_;
};

template <typename T>
MsPtr<T> operator+(typename MsPtr<T>::difference_type offset, const MsPtr<T>& ptr) {
    return ptr + offset;
}

} 