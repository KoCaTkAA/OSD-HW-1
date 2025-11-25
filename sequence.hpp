#pragma once

#include <cstddef>

#include "smart_pointers.hpp"

namespace smartptr {

template <typename T>
class Sequence {
public:
    virtual ~Sequence() = default;

    virtual std::size_t size() const noexcept = 0;
    virtual bool empty() const noexcept = 0;

    virtual ShrdPtr<T> at(std::size_t index) = 0;
    virtual ShrdPtr<T> front() = 0;
    virtual ShrdPtr<T> back() = 0;

    virtual void append(const ShrdPtr<T>& ptr) = 0;
    virtual void prepend(const ShrdPtr<T>& ptr) = 0;
    virtual void insert(std::size_t index, const ShrdPtr<T>& ptr) = 0;

    virtual void clear() = 0;

    virtual ShrdPtr<Sequence<T>> clone() const = 0;
    virtual ShrdPtr<Sequence<T>> sub_sequence(std::size_t start, std::size_t end) const = 0;
};

} 