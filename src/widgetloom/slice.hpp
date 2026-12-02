#pragma once

#include <span>
#include <type_traits>

#include "sus/collections/slice.h"

namespace nv::egui::detail {

// The span already bounds the borrowed storage. An empty slice must use
// Subspace's empty representation, since a span can hold a null pointer.
template <typename T, std::size_t Extent>
[[nodiscard]] constexpr auto as_slice(std::span<T, Extent> view) noexcept
    -> sus::Slice<std::remove_const_t<T>> {
    using Slice = sus::Slice<std::remove_const_t<T>>;
    if (view.empty())
        return Slice();
    return Slice::from_raw_parts(sus::marker::unsafe_fn, view.data(), sus::usize(view.size()));
}

template <typename T, std::size_t Extent>
[[nodiscard]] constexpr auto as_mut_slice(std::span<T, Extent> view) noexcept -> sus::SliceMut<T> {
    if (view.empty())
        return sus::SliceMut<T>();
    return sus::SliceMut<T>::from_raw_parts_mut(sus::marker::unsafe_fn, view.data(),
                                                sus::usize(view.size()));
}

} // namespace nv::egui::detail
