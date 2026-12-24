// A std::function from scratch. The one idea is type erasure: the caller sees
// only the signature R(Args...), a small virtual wrapper remembers the real type.
#pragma once

#include <concepts>
#include <functional>   // std::invoke, std::bad_function_call
#include <memory>
#include <type_traits>
#include <utility>

namespace koen {

// Declared, never defined: makes function<int> (not a function type) an error.
template <typename Signature>
class function;

// Matches only a function type and splits it up:
// function<int(double, char)>  ->  R = int, Args = {double, char}
template <typename R, typename... Args>
class function<R(Args...)> {
    // 1. The interface. No F in here: this is the type-erased view.
    struct CallableBase {
        virtual ~CallableBase() = default;            // lets us delete through a base pointer
        virtual R call(Args... args) = 0;             // run the stored callable
        virtual std::unique_ptr<CallableBase> clone() const = 0;  // deep copy
    };

    // 2. One wrapper per callable type F. The only place that knows F.
    template <typename F>
    struct CallableImpl final : CallableBase {
        F f;                                          // the stored callable (we own this copy)

        explicit CallableImpl(F fn) : f(std::move(fn)) {}  // take by value, move into the member

        R call(Args... args) override {
            // Calls f(args...) and converts the result to R. When R is void the
            // result is simply dropped (C++23 spells both cases std::invoke_r<R>).
            // forward<Args>: by-value arguments are moved on, references stay references.
            if constexpr (std::is_void_v<R>)
                std::invoke(f, std::forward<Args>(args)...);
            else
                return std::invoke(f, std::forward<Args>(args)...);
        }

        std::unique_ptr<CallableBase> clone() const override {
            return std::make_unique<CallableImpl>(f);  // F is known here, so we can copy it
        }
    };

    // 3. The only data member. nullptr means "empty".
    std::unique_ptr<CallableBase> ptr_;

public:
    function() noexcept = default;                    // empty
    function(std::nullptr_t) noexcept {}              // empty

    // From any callable. D is the type we store: F without const/reference,
    // and with a function turned into a function pointer ("decay").
    template <typename F, typename D = std::decay_t<F>>
        requires (!std::same_as<D, function>)            // a function itself goes to copy/move instead
              && std::copy_constructible<D>              // clone() must be able to copy it
              && std::is_invocable_r_v<R, D&, Args...>   // d(args...) must give something convertible to R
    function(F&& f)
        : ptr_(std::make_unique<CallableImpl<D>>(std::forward<F>(f))) {}

    // Copy: unique_ptr cannot copy, so the wrapper clones itself.
    function(const function& other)
        : ptr_(other.ptr_ ? other.ptr_->clone() : nullptr) {}

    // Clone first, then replace: safe for a = a, and unchanged if clone() throws.
    function& operator=(const function& other) {
        ptr_ = other.ptr_ ? other.ptr_->clone() : nullptr;
        return *this;
    }

    // Move: hand over the pointer, the source becomes empty.
    function(function&&) noexcept = default;
    function& operator=(function&&) noexcept = default;

    explicit operator bool() const noexcept { return ptr_ != nullptr; }  // "if (f)"

    R operator()(Args... args) const {
        if (!ptr_) throw std::bad_function_call{};       // calling an empty function
        return ptr_->call(std::forward<Args>(args)...);  // virtual call into CallableImpl<F>
    }
};

} // namespace koen
