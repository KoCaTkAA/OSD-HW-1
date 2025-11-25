#include "smart_pointers.hpp"
#include "array_sequence.hpp"
#include "ms_ptr.hpp"
#include "memory_span.hpp"

#include <iostream>
#include <sstream>
#include <string>
#include <vector>
#include <chrono>
#include <memory>
#include <iomanip>

using smartptr::ArraySequence;
using smartptr::Sequence;
using smartptr::ShrdPtr;
using smartptr::SmrtPtr;
using smartptr::UnqPtr;
using smartptr::MemorySpan;
using smartptr::MsPtr;

struct Tracked {
    explicit Tracked(int v = 0) : value(v) {
        ++alive_instances;
        ++constructions;
    }

    Tracked(const Tracked& other) : value(other.value) {
        ++alive_instances;
        ++constructions;
    }

    Tracked& operator=(const Tracked& other) {
        value = other.value;
        return *this;
    }

    ~Tracked() {
        --alive_instances;
        ++destructions;
    }

    static void reset() {
        alive_instances = 0;
        constructions = 0;
        destructions = 0;
    }

    static int alive() {
        return alive_instances;
    }

    static int constructed() {
        return constructions;
    }

    static int destroyed() {
        return destructions;
    }

    int value{};

    static inline int alive_instances{0};       // сколько объектов Tracked живо
    static inline int constructions{0};         // сколько раз вызывались конструкторы
    static inline int destructions{0};          // сколько раз вызывались деструкторы
};

struct AssertionError : std::runtime_error {
    using std::runtime_error::runtime_error;
};

inline void assert_true(bool condition, const char* expr, const char* file, int line, const char* msg = nullptr) {
    if (!condition) {
        std::ostringstream oss;
        oss << "Assertion failed: (" << expr << ") at " << file << ":" << line;
        if (msg) {
            oss << " -> " << msg;
        }
        throw AssertionError(oss.str());
    }
}

#define EXPECT_TRUE(expr, ...) assert_true(static_cast<bool>(expr), #expr, __FILE__, __LINE__, ##__VA_ARGS__)

// --- тесты на функциональность ---

// Базовая корректность: подсчёт ссылок в SmrtPtr.
void test_smrtptr_reference_counting() {
    Tracked::reset();
    {
        auto ptr = SmrtPtr<Tracked>::make(42);
        EXPECT_TRUE(ptr);
        EXPECT_TRUE(ptr.use_count() == 1);
        EXPECT_TRUE(Tracked::alive() == 1);

        {
            SmrtPtr<Tracked> second = ptr;
            EXPECT_TRUE(ptr.use_count() == 2);
            EXPECT_TRUE(second.use_count() == 2);
            EXPECT_TRUE(Tracked::alive() == 1);
        }

        EXPECT_TRUE(ptr.use_count() == 1);
    }
    EXPECT_TRUE(Tracked::alive() == 0);
    EXPECT_TRUE(Tracked::constructed() == Tracked::destroyed());
}

// Проверка перемещения для UnqPtr.
void test_unqptr_move_semantics() {
    Tracked::reset();
    UnqPtr<Tracked> unique(new Tracked(7));
    EXPECT_TRUE(unique);
    EXPECT_TRUE(unique->value == 7);

    UnqPtr<Tracked> moved = std::move(unique);
    EXPECT_TRUE(!unique);
    EXPECT_TRUE(moved);
    EXPECT_TRUE(moved->value == 7);

    moved.reset();
    EXPECT_TRUE(Tracked::alive() == 0);
}

// ShrdPtr поддерживает полиморфизм (приведение производного к базовому).
void test_shrdptr_polymorphism() {
    struct DerivedTracked : Tracked {
        using Tracked::Tracked;
    };

    Tracked::reset();
    auto derived = ShrdPtr<DerivedTracked>::make(11);
    ShrdPtr<Tracked> base = derived;
    EXPECT_TRUE(base.use_count() == 2);
    EXPECT_TRUE(derived.use_count() == 2);
    EXPECT_TRUE(Tracked::alive() == 1);
}

// ShrdPtr можно сконструировать из UnqPtr, сохранив владение.
void test_shrdptr_from_unique() {
    Tracked::reset();
    {
        UnqPtr<Tracked> unique(new Tracked(5));
        ShrdPtr<Tracked> shared(std::move(unique));
        EXPECT_TRUE(!unique);
        EXPECT_TRUE(shared);
        EXPECT_TRUE(shared.use_count() == 1);
    }
    EXPECT_TRUE(Tracked::alive() == 0);
}

// Базовые операции ArraySequence (append, prepend, insert, clone, clear).
void test_array_sequence_operations() {
    Tracked::reset();
    ArraySequence<Tracked> sequence;
    sequence.append(ShrdPtr<Tracked>::make(1));
    sequence.prepend(ShrdPtr<Tracked>::make(0));
    sequence.insert(1, ShrdPtr<Tracked>::make(42));

    EXPECT_TRUE(sequence.size() == 3);
    EXPECT_TRUE(sequence.at(0)->value == 0);
    EXPECT_TRUE(sequence.at(1)->value == 42);
    EXPECT_TRUE(sequence.at(2)->value == 1);

    auto clone = sequence.clone();
    EXPECT_TRUE(clone->size() == sequence.size());

    sequence.clear();
    EXPECT_TRUE(sequence.empty());
    clone->clear();
    EXPECT_TRUE(Tracked::alive() == 0);
}

// Интерфейс Sequence используется полиморфно.
void test_sequence_polymorphism() {
    auto concrete = ShrdPtr<ArraySequence<int>>::make();
    ShrdPtr<Sequence<int>> poly = concrete;
    poly->append(ShrdPtr<int>::make(1));
    poly->append(ShrdPtr<int>::make(2));
    EXPECT_TRUE(poly->size() == 2);
    poly->clear();
}

// Полиморфный контейнер принимает shared_ptr на базовый и производный типы.
void test_polymorphic_container_add_shared_ptr() {
    Tracked::reset();
    {
        struct PolyBase : Tracked {
            using Tracked::Tracked;
            virtual ~PolyBase() = default;
        };
        struct PolyDerived : PolyBase {
            using PolyBase::PolyBase;
        };

        ArraySequence<PolyBase> sequence;
        auto derived_ptr = ShrdPtr<PolyDerived>::make(10);
        sequence.append(derived_ptr); // РґРѕР±Р°РІР»СЏРµРј ShrdPtr РЅР° РїСЂРѕРёР·РІРѕРґРЅС‹Р№ РІ РєРѕРЅС‚РµР№РЅРµСЂ Р±Р°Р·РѕРІРѕРіРѕ

        EXPECT_TRUE(sequence.size() == 1);
        EXPECT_TRUE(Tracked::alive() == 1);
        EXPECT_TRUE(derived_ptr.use_count() == 2); // 1 РІ Р»РѕРєР°Р»СЊРЅРѕР№ РїРµСЂРµРјРµРЅРЅРѕР№ + 1 РІ sequence

        sequence.append(ShrdPtr<PolyBase>::make(20)); // РґРѕР±Р°РІР»СЏРµРј РµС‰С‘ РѕРґРёРЅ Р±Р°Р·РѕРІС‹Р№ РѕР±СЉРµРєС‚
        EXPECT_TRUE(sequence.size() == 2);
        EXPECT_TRUE(Tracked::alive() == 2);
    }
    EXPECT_TRUE(Tracked::alive() == 0);
    EXPECT_TRUE(Tracked::constructed() == Tracked::destroyed());
}

// Множественное наследование корректно через умные указатели.
void test_multiple_inheritance() {
    struct I1 { virtual ~I1() = default; virtual int f1() const = 0; };
    struct I2 { virtual ~I2() = default; virtual int f2() const = 0; };
    struct MI final : I1, I2 {
        int f1() const override { return 1; }
        int f2() const override { return 2; }
    };


    ShrdPtr<MI> mi_s = ShrdPtr<MI>::make();
    ShrdPtr<I1> i1_s = mi_s;
    ShrdPtr<I2> i2_s = mi_s;
    EXPECT_TRUE(i1_s->f1() == 1);
    EXPECT_TRUE(i2_s->f2() == 2);
    EXPECT_TRUE(mi_s.use_count() == 3);
    EXPECT_TRUE(i1_s.use_count() == 3);


    SmrtPtr<MI> mi_c = SmrtPtr<MI>::make();
    SmrtPtr<I1> i1_c = mi_c; 
    SmrtPtr<I2> i2_c = mi_c; 

    EXPECT_TRUE(mi_c.use_count() == 3);
    EXPECT_TRUE(i1_c.use_count() == 3);

    EXPECT_TRUE(i1_c->f1() == 1);
    EXPECT_TRUE(i2_c->f2() == 2);
}

// Полный функционал MemorySpan и MsPtr.
void test_memory_span_and_msptr() {
    MemorySpan<Tracked> span;
    span.append(Tracked(10));
    span.append(Tracked(20));
    span.append(Tracked(30));


    ShrdPtr<Tracked> s_ptr = span.Copy(1);
    EXPECT_TRUE(s_ptr->value == 20);
    EXPECT_TRUE(s_ptr.use_count() == 2);



    MsPtr<Tracked> m_ptr = span.Locate(0);
    EXPECT_TRUE(m_ptr->value == 10);
    m_ptr++;
    EXPECT_TRUE((*m_ptr).value == 20);
    
    MsPtr<Tracked> m_ptr2 = m_ptr + 1;
    EXPECT_TRUE(m_ptr2->value == 30);
    EXPECT_TRUE((m_ptr2 - m_ptr) == 1);


    bool thrown = false;
    try {
        m_ptr2++; 
        m_ptr2++; 
    } catch (const std::out_of_range&) {
        thrown = true;
    }
    EXPECT_TRUE(thrown);

    // Get()
    Tracked::reset();
    MemorySpan<Tracked> span2;
    span2.append(Tracked(100));
    span2.append(Tracked(200));

    ShrdPtr<Tracked> shared_copy = span2.Copy(1); 

    thrown = false;
    try {
        span2.Get(1);
    } catch (const std::runtime_error&) {
        thrown = true;
    }
    EXPECT_TRUE(thrown);

    shared_copy.reset(); 

    UnqPtr<Tracked> u_ptr = span2.Get(0); 
    EXPECT_TRUE(u_ptr->value == 100);
    

    EXPECT_TRUE(span2.size() == 1);
    ShrdPtr<Tracked> last_element = span2.Copy(0);
    EXPECT_TRUE(last_element != nullptr, "Pointer from Copy(0) after Get() must be valid.");
    EXPECT_TRUE(last_element->value == 200, "The value of the remaining element should be 200.");
    
    u_ptr.reset();
    EXPECT_TRUE(Tracked::alive() == 1); 
}


// --- Нагрузочные тесты ---

// массовое создание, копирование и очистка для SmrtPtr.
void test_smrtptr_mass_allocation_and_release() {
    Tracked::reset();
    const int count = 50000;

    std::vector<SmrtPtr<Tracked>> refs;
    refs.reserve(count);
    for (int i = 0; i < count; ++i) {
        refs.push_back(SmrtPtr<Tracked>::make(i));
    }
    EXPECT_TRUE(Tracked::alive() == count);
    EXPECT_TRUE(refs[0].use_count() == 1);

    std::vector<SmrtPtr<Tracked>> copies;
    copies.reserve(count);
    for (int i = 0; i < count; ++i) {
        copies.push_back(refs[i]);
    }
    EXPECT_TRUE(refs[0].use_count() == 2);

    refs.clear();
    copies.clear();

    EXPECT_TRUE(Tracked::alive() == 0);
    EXPECT_TRUE(Tracked::constructed() == Tracked::destroyed());
}

// обход большого MemorySpan, выборки и освобождение.
void test_memory_span_stress_operations() {
    Tracked::reset();
    MemorySpan<Tracked> span;
    const int count = 5000;
    for (int i = 0; i < count; ++i) {
        span.append(Tracked(i));
    }
    EXPECT_TRUE(span.size() == static_cast<std::size_t>(count));

    // РџСЂРѕРІРµСЂСЏРµРј РѕР±С…РѕРґ РІСЃРµС… msptr
    auto cursor = span.Locate(0);
    long long sum = 0;
    for (int i = 0; i < count; ++i) {
        EXPECT_TRUE(cursor->value == i);                                    // все элементы в нужном порядке
        sum += cursor->value;
        ++cursor;
    }
    EXPECT_TRUE(sum == static_cast<long long>(count - 1) * count / 2);      // все элементы в нужных значениях и количестве

    std::vector<UnqPtr<Tracked>> extracted;
    extracted.reserve(count / 3 + 2);
    for (std::size_t idx = span.size(); idx > 0; idx = idx > 3 ? idx - 3 : 0) {
        std::size_t remove_index = idx - 1;
        UnqPtr<Tracked> unique = span.Get(remove_index);
        EXPECT_TRUE(unique != nullptr);
        EXPECT_TRUE(unique->value == static_cast<int>(remove_index));
        extracted.push_back(std::move(unique));
        if (idx < 3) {
            break;
        }
    }

    EXPECT_TRUE(span.size() == static_cast<std::size_t>(count - extracted.size()));

    extracted.clear();
    while (!span.empty()) {
        UnqPtr<Tracked> last = span.Get(span.size() - 1);
        EXPECT_TRUE(last != nullptr);
        last.reset();
    }

    EXPECT_TRUE(Tracked::alive() == 0);
    EXPECT_TRUE(Tracked::constructed() == Tracked::destroyed());
}

// Замеры времени
template <typename Fn>
long long measure_execution_time_ms(Fn fn) {
    auto start = std::chrono::high_resolution_clock::now();
    fn();
    auto end = std::chrono::high_resolution_clock::now();
    return std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();
}

// Показатели
void run_performance_benchmarks() {
    const int N = 10000000; 
    std::cout << "\n--- Performance Benchmarks (N = " << N << ") ---\n";
    std::cout << std::left << std::setw(20) << "Test Case" << std::setw(15) << "smartptr::ShrdPtr"
              << std::setw(15) << "smartptr::SmrtPtr" << std::setw(15) << "std::shared_ptr"
              << std::setw(15) << "Raw Pointers" << "\n";
    std::cout << std::string(80, '-') << "\n";

    // создание и уничтожение
    long long shrd_creation, smrt_creation, std_creation, raw_creation;

    shrd_creation = measure_execution_time_ms([&] {
        for (int i = 0; i < N; ++i) {
            ShrdPtr<int> p = ShrdPtr<int>::make(i);
        }
    });

    smrt_creation = measure_execution_time_ms([&] {
        for (int i = 0; i < N; ++i) {
            SmrtPtr<int> p = SmrtPtr<int>::make(i);
        }
    });

    std_creation = measure_execution_time_ms([&] {
        for (int i = 0; i < N; ++i) {
            std::shared_ptr<int> p = std::make_shared<int>(i);
        }
    });

    raw_creation = measure_execution_time_ms([&] {
        for (int i = 0; i < N; ++i) {
            int* p = new int(i);
            delete p;
        }
    });

    std::cout << std::left << std::setw(20) << "Creation/Destruction"
              <<  shrd_creation << std::setw(12) <<" ms"
              <<  smrt_creation << std::setw(12) <<" ms"
              <<  std_creation << std::setw(12) <<" ms"
              <<  raw_creation << " ms" << "\n";


    // копирование
    long long shrd_copy, smrt_copy, std_copy, raw_copy;

    ShrdPtr<int> shrd_orig = ShrdPtr<int>::make(0);
    shrd_copy = measure_execution_time_ms([&] {
        for (int i = 0; i < N; ++i) {
            ShrdPtr<int> p = shrd_orig;
        }
    });

    SmrtPtr<int> smrt_orig = SmrtPtr<int>::make(0);
    smrt_copy = measure_execution_time_ms([&] {
        for (int i = 0; i < N; ++i) {
            SmrtPtr<int> p = smrt_orig;
        }
    });

    std::shared_ptr<int> std_orig = std::make_shared<int>(0);
    std_copy = measure_execution_time_ms([&] {
        for (int i = 0; i < N; ++i) {
            std::shared_ptr<int> p = std_orig;
        }
    });

    int* raw_orig = new int(0);
    raw_copy = measure_execution_time_ms([&] {
        for (int i = 0; i < N; ++i) {
            int* p = raw_orig;
            (void)p; 
        }
    });
    delete raw_orig;

    std::cout << std::left << std::setw(20) << "Copying"
              <<  shrd_copy << std::setw(12) << " ms"
              <<  smrt_copy << std::setw(12) << " ms"
              <<  std_copy << std::setw(12) <<" ms"
              <<  raw_copy << std::setw(12) <<" ms" << "\n";

    std::cout << std::string(80, '-') << "\n";
}

struct TestCase {
    const char* name;
    void (*fn)();
    bool is_stress{false};
    bool is_benchmark{false};
};

int main() {
    std::vector<TestCase> tests = {
        {"SmrtPtr reference counting", test_smrtptr_reference_counting},
        {"UnqPtr move semantics", test_unqptr_move_semantics},
        {"ShrdPtr polymorphism", test_shrdptr_polymorphism},
        {"ShrdPtr from unique ownership", test_shrdptr_from_unique},
        {"ArraySequence operations", test_array_sequence_operations},
        {"Sequence polymorphic usage", test_sequence_polymorphism},
        {"Polymorphic container can add ShrdPtr", test_polymorphic_container_add_shared_ptr},
        {"Multiple inheritance pointer correctness", test_multiple_inheritance},
        {"MemorySpan and MsPtr functionality", test_memory_span_and_msptr},
        {"SmrtPtr mass allocation and cleanup", test_smrtptr_mass_allocation_and_release, true},
        {"MemorySpan stress operations", test_memory_span_stress_operations, true},
        {"Performance benchmarks", run_performance_benchmarks, false, true},
    };

    int passed = 0;
    for (const auto& test : tests) {
        try {
            long long elapsed_ms = measure_execution_time_ms([&test] { test.fn(); });
            ++passed;
            const char* tag = test.is_benchmark ? "[BENCH] " : (test.is_stress ? "[STRESS] " : "");
            std::cout << "[ OK ] " << tag << test.name
                      << " (" << elapsed_ms << " ms)\n";
        } catch (const AssertionError& err) {
            const char* tag = test.is_benchmark ? "[BENCH] " : (test.is_stress ? "[STRESS] " : "");
            std::cout << "[FAIL] " << tag << test.name << " -> " << err.what() << "\n";
            return 1;
        } catch (const std::exception& err) {
            const char* tag = test.is_benchmark ? "[BENCH] " : (test.is_stress ? "[STRESS] " : "");
            std::cout << "[FAIL] " << tag << test.name << " -> " << err.what() << "\n";
            return 1;
        }
    }

    std::cout << "All tests passed (" << passed << ")\n";

    return 0;
}

