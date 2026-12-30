#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <ranges>
#include <type_traits>
#include <utility>
#include <vector>

#include "utils/ensure.h"

namespace ufps
{
    template <class T, class Allocator = std::allocator<T>>
    class SparseSet
    {
    public:
        class Handle
        {
            inline static constexpr auto Invalid = std::numeric_limits<std::uint16_t>::max();

        public:
            constexpr Handle()
                : Handle(Invalid, Invalid)
            {
            }

            constexpr operator bool() const
            {
                return *this != Handle{};
            }

            constexpr auto operator<=>(const Handle &) const = default;

        private:
            constexpr explicit Handle(std::uint16_t index, std::uint16_t version)
                : _index{index},
                  _version{version}
            {
            }

            std::uint16_t _index;
            std::uint16_t _version;

            friend SparseSet;
        };

        struct HandleHash
        {
            auto operator()(const Handle &h) const noexcept -> std::size_t
            {
                std::uint32_t c = (h._index << 16) + h._version;
                return std::hash<std::uint32_t>{}(c);
            }
        };

        using value_type = T;
        using handle_type = Handle;

        constexpr SparseSet();

        template <class... Args>
        constexpr auto emplace(Args &&...args) -> handle_type
        {
            const auto dense_index = static_cast<std::uint16_t>(std::ranges::size(_data));
            _data.emplace_back(std::forward<Args>(args)...);

            auto sparse_index = static_cast<std::uint16_t>(std::ranges::size(_sparse));
            auto version = std::uint16_t{};

            if (!std::ranges::empty(_free))
            {
                sparse_index = _free.back();
                _free.pop_back();

                _sparse[sparse_index]._index = dense_index;
                ++_sparse[sparse_index]._version;
                version = _sparse[sparse_index]._version;
            }
            else
            {
                _sparse.push_back(handle_type{dense_index, version});
            }

            _dense.push_back(sparse_index);

            return handle_type{sparse_index, version};
        }

        template <class Self>
        constexpr auto operator[](this Self &&self, handle_type handle)
        {
            using RetType = std::conditional_t<std::is_const_v<std::remove_reference_t<Self>>, const value_type &, value_type &>;

            if (std::ranges::empty(self._dense))
            {
                return std::optional<RetType>{};
            }

            const auto sparse_index = handle._index;
            if (sparse_index >= std::ranges::size(self._sparse))
            {
                return std::optional<RetType>{};
            }

            const auto dense_index = self._sparse[sparse_index]._index;
            if (dense_index >= std::ranges::size(self._dense))
            {
                return std::optional<RetType>{};
            }

            if (self._dense[dense_index] != sparse_index || handle._version != self._sparse[sparse_index]._version)
            {
                return std::optional<RetType>{};
            }

            return std::optional<RetType>(self._data[dense_index]);
        }

        constexpr auto remove(handle_type handle);
        constexpr auto size() const -> std::size_t;

        constexpr auto empty() const -> bool;

        constexpr auto handles() const -> std::vector<handle_type>;

        template <class Self>
        constexpr auto data(this Self &&self);

    private:
        template <class U>
        using VectorRebind = std::vector<U, typename std::allocator_traits<Allocator>::template rebind_alloc<U>>;

        VectorRebind<handle_type> _sparse;
        VectorRebind<std::uint16_t> _dense;
        std::vector<T, Allocator> _data;
        VectorRebind<std::size_t> _free;
    };

    template <class T, class Allocator>
    constexpr SparseSet<T, Allocator>::SparseSet()
        : _sparse{},
          _dense{},
          _data{},
          _free{}
    {
    }

    template <class T, class Allocator>
    constexpr auto SparseSet<T, Allocator>::size() const -> std::size_t
    {
        return std::ranges::size(_data);
    }

    template <class T, class Allocator>
    constexpr auto SparseSet<T, Allocator>::empty() const -> bool
    {
        return std::ranges::empty(_data);
    }

    template <class T, class Allocator>
    constexpr auto SparseSet<T, Allocator>::remove(handle_type handle)
    {
        const auto sparse_index = handle._index;
        ensure(sparse_index < std::ranges::size(_sparse), "invalid handle: {}", sparse_index);

        const auto dense_index = _sparse[sparse_index]._index;
        ensure(dense_index < std::ranges::size(_dense), "invalid handle: {}", sparse_index);

        ensure(_dense[dense_index] == sparse_index, "invalid handle: {}", sparse_index);

        if (dense_index == std::ranges::size(_data) - 1zu)
        {
            _data.pop_back();
            _dense.pop_back();
            _sparse[sparse_index]._index = handle_type::Invalid;
            _free.push_back(sparse_index);

            return;
        }

        std::ranges::swap(_data[_sparse[sparse_index]._index], *(std::ranges::end(_data) - 1u));
        _data.pop_back();
        std::ranges::swap(_dense[_sparse[sparse_index]._index], *(std::ranges::end(_dense) - 1u));
        _dense.pop_back();

        _sparse[sparse_index]._index = handle_type::Invalid;
        _free.push_back(sparse_index);
        if (!std::ranges::empty(_dense))
        {
            _sparse[_dense[dense_index]]._index = dense_index;
        }
    }

    template <class T, class Allocator>
    constexpr auto SparseSet<T, Allocator>::handles() const -> std::vector<handle_type>
    {
        // we use handle_type in two ways, to store an index into the dense array internally and as an index to the sparse
        // array which we return to the user
        // here we convert from the internal representation to the user-facing one by replacing the index with the correct
        // one if it's valid and filtering out invalid handles
        return std::views::enumerate(_sparse) |
               std::views::transform(
                   [](const auto &e)
                   {
                       const auto &[index, handle] = e;
                       const auto correct_index = handle._index == handle_type::Invalid ? handle._index : index;
                       return handle_type{static_cast<std::uint16_t>(correct_index), handle._version};
                   }) |
               std::views::filter([](const auto &e)
                                  { return e._index != handle_type::Invalid; }) |
               std::ranges::to<std::vector>();
    }

    template <class T, class Allocator>
    template <class Self>
    constexpr auto SparseSet<T, Allocator>::data(this Self &&self)
    {
        using SpanType = std::conditional_t<std::is_const_v<std::remove_reference_t<Self>>, std::span<const T>, std::span<T>>;

        return SpanType(std::ranges::data(self._data), std::ranges::size(self._data));
    }
}