#include "smart_pointers.hpp"
#include "array_sequence.hpp"

#include <iostream>
#include <string>

using smartptr::ArraySequence;
using smartptr::Sequence;
using smartptr::ShrdPtr;
using smartptr::SmrtPtr;
using smartptr::UnqPtr;

struct Base {
    virtual ~Base() = default;
    virtual std::string name() const = 0;
};

struct Derived : Base {
    explicit Derived(std::string label) : label(std::move(label)) {}

    std::string name() const override {
        return "Derived(" + label + ")";
    }

    std::string label;
};

struct AnotherDerived : Base {
    explicit AnotherDerived(int value) : value(value) {}

    std::string name() const override {
        return "AnotherDerived(" + std::to_string(value) + ")";
    }

    int value;
};

int main() {
    std::cout << "=== SmrtPtr demonstration ===\n";
    auto specialized = SmrtPtr<Derived>::make("alpha");
    SmrtPtr<Base> base_view = specialized;
    std::cout << "Stored object: " << base_view->name()
              << " | use_count=" << base_view.use_count() << "\n";

    {
        auto another_view = base_view;
        std::cout << "After copy: use_count=" << base_view.use_count() << "\n";
    }
    std::cout << "After scope: use_count=" << base_view.use_count() << "\n\n";

    std::cout << "=== UnqPtr and ShrdPtr interoperability ===\n";
    UnqPtr<Derived> unique(new Derived("beta"));
    ShrdPtr<Base> shared_from_unique(std::move(unique));
    std::cout << "Shared from unique: " << shared_from_unique->name()
              << " | use_count=" << shared_from_unique.use_count() << "\n";

    auto shared_copy = shared_from_unique;
    std::cout << "After copy: use_count=" << shared_from_unique.use_count() << "\n";
    shared_copy.reset();
    std::cout << "After reset copy: use_count=" << shared_from_unique.use_count() << "\n\n";

    std::cout << "\n=== Sequence demonstrations ===\n";
    ArraySequence<Base> sequence;
    sequence.append(ShrdPtr<Derived>::make("alpha"));
    sequence.append(ShrdPtr<AnotherDerived>::make(123));
    sequence.prepend(ShrdPtr<Derived>::make("beta"));

    for (std::size_t i = 0; i < sequence.size(); ++i) {
        auto ptr = sequence.at(i);
        std::cout << "sequence[" << i << "] -> " << ptr->name()
                  << " | use_count=" << ptr.use_count() << "\n";
    }

    auto middle = sequence.sub_sequence(1, 2);
    std::cout << "Subsequence clone size: " << middle->size() << "\n";
    auto cloned = sequence.clone();
    std::cout << "Cloned sequence size: " << cloned->size() << "\n";

    ArraySequence<int> numbers{1, 2, 3};
    numbers.prepend(ShrdPtr<int>::make(0));
    numbers.insert(2, ShrdPtr<int>::make(42));
    std::cout << "ArraySequence contents: ";
    for (std::size_t i = 0; i < numbers.size(); ++i) {
        std::cout << *numbers.at(i) << (i + 1 == numbers.size() ? "" : ", ");
    }
    std::cout << "\n";

    return 0;
}
