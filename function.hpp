// std::function from scratch: the caller sees only R(Args...), a small
// virtual wrapper remembers the real callable type.
#pragma once

#include <concepts>
#include <functional>
#include <memory>
#include <type_traits>
#include <utility>

namespace koen {

template <typename Signature>
class function;                                   // only the R(Args...) form below is defined

template <typename R, typename... Args>
class function<R(Args...)> {
    struct CallableBase {
        virtual ~CallableBase() = default;
        virtual R call(Args... args) = 0;
        virtual std::unique_ptr<CallableBase> clone() const = 0;
    };

    template <typename F>
    struct CallableImpl final : CallableBase {    // the only place that knows F
        F f;

        explicit CallableImpl(F fn) : f(std::move(fn)) {}

        R call(Args... args) override {
            if constexpr (std::is_void_v<R>)
                std::invoke(f, std::forward<Args>(args)...);
            else
                return std::invoke(f, std::forward<Args>(args)...);
        }

        std::unique_ptr<CallableBase> clone() const override {
            return std::make_unique<CallableImpl>(f);
        }
    };

    std::unique_ptr<CallableBase> ptr_;           // nullptr means empty

public:
    function() noexcept = default;
    function(std::nullptr_t) noexcept {}

    template <typename F, typename D = std::decay_t<F>>
        requires (!std::same_as<D, function>)
              && std::copy_constructible<D>       // clone() has to copy it
              && std::is_invocable_r_v<R, D&, Args...>
    function(F&& f)
        : ptr_(std::make_unique<CallableImpl<D>>(std::forward<F>(f))) {}

    function(const function& other)
        : ptr_(other.ptr_ ? other.ptr_->clone() : nullptr) {}

    function& operator=(const function& other) {  // clone first, so a = a is fine
        ptr_ = other.ptr_ ? other.ptr_->clone() : nullptr;
        return *this;
    }

    function(function&&) noexcept = default;
    function& operator=(function&&) noexcept = default;

    explicit operator bool() const noexcept { return ptr_ != nullptr; }

    R operator()(Args... args) const {
        if (!ptr_) throw std::bad_function_call{};
        return ptr_->call(std::forward<Args>(args)...);
    }
};

} // namespace koen
