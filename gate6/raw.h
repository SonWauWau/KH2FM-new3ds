/* a vector whose new elements are not set to 0 first: for what is written over at once anyway */
#pragma once
#include <memory>
#include <vector>
template <class T> struct RawMem : std::allocator<T> { template <class U> struct rebind { using other = RawMem<U>; }; RawMem() = default; template <class U> RawMem(const RawMem<U>&) {} template <class U> void construct(U* p) noexcept { ::new ((void*)p) U; } template <class U, class... A> void construct(U* p, A&&... a) { ::new ((void*)p) U(std::forward<A>(a)...); } };
template <class T> using raw_vector = std::vector<T, RawMem<T>>;
