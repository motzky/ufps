#pragma once

#include <atomic>
#include <concepts>
#include <cstdint>
#include <queue>

#include "concurrency/cond_var.h"
#include "concurrency/lock.h"

namespace ufps
{

    namespace impl
    {
        template <class T>
        concept CanFront = requires(T t) { t.front(); };

        template <class T>
        concept CanPop = requires(T t) { t.pop(); };

        template <class T>
        concept CanTop = requires(T t) { t.top(); };

    }

    template <class T, class Q = std::queue<T>>
    class ConcurrentQueue
    {
    public:
        auto pop() -> T
            requires impl::CanFront<Q>
        {
            const auto lock = std::scoped_lock{_lock};
            --_size;

            auto obj = std::move(_q.front());
            _q.pop();

            return obj;
        }

        auto pop() -> T
            requires impl::CanTop<Q>
        {
            const auto lock = std::scoped_lock{_lock};
            --_size;

            auto obj = std::move(_q.top());
            _q.pop();

            return obj;
        }

        auto push(T &&obj) -> void
        {
            const auto lock = std::scoped_lock{_lock};
            ++_size;
            _q.push(std::forward<T>(obj));
        }

        auto push(auto &&...objs) -> void
        {
            const auto lock = std::scoped_lock{_lock};
            _size += sizeof...(objs);
            (_q.push(std::forward<T>(objs)), ...);
        }

        auto push_range(std::span<T> objs)
        {
            const auto lock = std::scoped_lock{_lock};
            _size += std::ranges::size(objs);

            _q.push_range(objs);
        }

        auto empty() const -> bool
        {
            return _size == 0u;
        }

        auto size() const -> std::uint32_t
        {
            return _size;
        }

        auto yield() -> Q
        {
            auto q = Q{};

            {
                const auto lock = std::scoped_lock{_lock};
                std::ranges::swap(q, _q);
                _size = 0u;
            }

            return q;
        }

    private:
        Q _q;
        Lock<> _lock;
        CondVar _cv;
        std::atomic<std::uint32_t> _size;
    };

}