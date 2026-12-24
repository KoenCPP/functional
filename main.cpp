// Tests for koen::function: every kind of callable, copy and move semantics,
// argument forwarding, and the empty state.
#include "function.hpp"

#undef NDEBUG                           // the asserts are the tests, keep them in Release too
#include <cassert>
#include <cstddef>
#include <iostream>
#include <memory>
#include <string>
#include <type_traits>
#include <utility>

using koen::function;

static int twice(int x) { return 2 * x; }

struct Adder {
    int base;
    int operator()(int x) const { return base + x; }
};

struct MoveOnly {
    MoveOnly() = default;
    MoveOnly(MoveOnly&&) = default;
    MoveOnly(const MoveOnly&) = delete;
    void operator()() const {}
};

static void test_kinds_of_callables()
{
    function<int(int)> f = twice;                      // function (decays to pointer)
    assert(f(21) == 42);

    f = &twice;                                        // function pointer
    assert(f(1) == 2);

    f = Adder{10};                                     // functor
    assert(f(5) == 15);

    int captured = 100;
    f = [captured](int x) { return captured + x; };    // lambda with state
    assert(f(1) == 101);

    function<double(int)> widen = twice;               // return type converted int -> double
    assert(widen(3) == 6.0);

    function<void(int)> discard = twice;               // non-void result dropped for R = void
    discard(1);

    function<std::size_t(const std::string&)> len = [](const std::string& s) { return s.size(); };
    assert(len("hello") == 5);
}

static void test_empty()
{
    function<int()> f;
    assert(!f);

    function<int()> g = nullptr;
    assert(!g);

    bool threw = false;
    try { f(); } catch (const std::bad_function_call&) { threw = true; }
    assert(threw);

    f = [] { return 1; };
    assert(f && f() == 1);
}

static void test_copy_is_deep()
{
    int calls = 0;
    function<int()> a = [calls]() mutable { return ++calls; };  // each copy owns its own counter
    assert(a() == 1 && a() == 2);

    function<int()> b = a;                             // clone: b starts where a is now
    assert(b() == 3);
    assert(a() == 3);                                  // a was not touched by b

    function<int()> c;
    c = a;                                             // copy assignment
    assert(c() == 4 && a() == 4);

    a = a;                                             // self-assignment stays valid
    assert(a() == 5);

    const function<int()> empty;
    b = empty;                                         // copying an empty function empties the target
    assert(!b);
}

static void test_move_leaves_source_empty()
{
    function<int(int)> a = Adder{1};
    function<int(int)> b = std::move(a);
    assert(b(1) == 2);
    assert(!a);                                        // unique_ptr moved out

    function<int(int)> c;
    c = std::move(b);
    assert(c(2) == 3 && !b);

    static_assert(std::is_nothrow_move_constructible_v<function<int()>>);
    static_assert(std::is_nothrow_move_assignable_v<function<int()>>);
}

static void test_argument_forwarding()
{
    // Reference parameter: the callee sees the caller's object.
    function<void(int&)> inc = [](int& x) { ++x; };
    int n = 0;
    inc(n);
    assert(n == 1);

    // Move-only parameter by value: forwarded, not copied.
    function<int(std::unique_ptr<int>)> take = [](std::unique_ptr<int> p) { return *p; };
    assert(take(std::make_unique<int>(9)) == 9);

    // Rvalue reference parameter.
    function<std::string(std::string&&)> steal = [](std::string&& s) { return std::move(s); };
    std::string src = "moved";
    std::string dst = steal(std::move(src));
    assert(dst == "moved");
}

static void test_constraints()
{
    static_assert(!std::is_constructible_v<function<void()>, MoveOnly>);      // clone() needs a copy
    static_assert(!std::is_constructible_v<function<int()>, int>);            // not callable
    static_assert(!std::is_constructible_v<function<int()>, int (*)(int)>);   // wrong arity
    static_assert(!std::is_constructible_v<function<int()>, std::string (*)()>);  // result not convertible
    static_assert(std::is_constructible_v<function<void(int)>, int (*)(int)>);    // result dropped
    static_assert(sizeof(function<void()>) == sizeof(void*));                 // one pointer, nothing else
}

int main()
{
    test_kinds_of_callables();
    test_empty();
    test_copy_is_deep();
    test_move_leaves_source_empty();
    test_argument_forwarding();
    test_constraints();
    std::cout << "All tests passed.\n";
}
