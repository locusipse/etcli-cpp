// @file allocation_guard.cpp
// @brief Instrumented global allocation functions backing ADR 0002.
//
// Ported from argpcli's tests/allocation_guard.cpp, which is the mechanism
// that made its allocation-free claim evidence rather than intent. Arming
// `etcli_test::allocation_forbidden` makes any library-initiated allocation
// abort the process at the point of the allocation, so a violation shows up
// as a stack trace inside the offending call rather than as a vague
// end-of-run number.
//
// Two properties worth preserving as this grows:
//
//   * `std::abort()`, not a counter checked afterwards. A counter tells you
//     that something allocated; aborting tells you what.
//   * External linkage on the flag, so sibling test TUs can arm this same
//     guard around their own cases without duplicating the operator
//     overrides — the whole adversarial-input suite in argpcli arms it that
//     way, and the port will too.
//
// The guard lives in the test binary only; the library never links it.
#include <cstdlib>
#include <new>

import std;

namespace etcli_test {

/// @brief When true, any allocation aborts the process.
bool allocation_forbidden = false;

} // namespace etcli_test

namespace {

using etcli_test::allocation_forbidden;

auto allocate(std::size_t size) -> void* {
  if (allocation_forbidden) {
    std::abort();
  }
  if (auto* memory = std::malloc(size)) {
    return memory;
  }
  throw std::bad_alloc{};
}

auto allocate(std::size_t size, std::align_val_t alignment) -> void* {
  if (allocation_forbidden) {
    std::abort();
  }
  auto const boundary = static_cast<std::size_t>(alignment);
  if (size > std::numeric_limits<std::size_t>::max() - (boundary - 1U)) {
    throw std::bad_alloc{};
  }
  auto const adjusted_size = ((size + boundary - 1U) / boundary) * boundary;
  if (auto* memory = std::aligned_alloc(boundary, adjusted_size)) {
    return memory;
  }
  throw std::bad_alloc{};
}

} // namespace

auto operator new(std::size_t size) -> void* {
  return allocate(size);
}

auto operator new[](std::size_t size) -> void* {
  return allocate(size);
}

auto operator new(std::size_t size, std::align_val_t alignment) -> void* {
  return allocate(size, alignment);
}

auto operator new[](std::size_t size, std::align_val_t alignment) -> void* {
  return allocate(size, alignment);
}

auto operator new(std::size_t size, std::nothrow_t const&) noexcept -> void* {
  try {
    return allocate(size);
  } catch (...) {
    return nullptr;
  }
}

auto operator new[](std::size_t size, std::nothrow_t const& tag) noexcept -> void* {
  return ::operator new(size, tag);
}

auto operator new(std::size_t size, std::align_val_t alignment, std::nothrow_t const&) noexcept -> void* {
  try {
    return allocate(size, alignment);
  } catch (...) {
    return nullptr;
  }
}

auto operator new[](std::size_t size, std::align_val_t alignment, std::nothrow_t const& tag) noexcept -> void* {
  return ::operator new(size, alignment, tag);
}

void operator delete(void* memory) noexcept {
  std::free(memory);
}

void operator delete[](void* memory) noexcept {
  std::free(memory);
}

void operator delete(void* memory, std::size_t) noexcept {
  std::free(memory);
}

void operator delete[](void* memory, std::size_t) noexcept {
  std::free(memory);
}

void operator delete(void* memory, std::align_val_t) noexcept {
  std::free(memory);
}

void operator delete[](void* memory, std::align_val_t) noexcept {
  std::free(memory);
}

void operator delete(void* memory, std::size_t, std::align_val_t) noexcept {
  std::free(memory);
}

void operator delete[](void* memory, std::size_t, std::align_val_t) noexcept {
  std::free(memory);
}

void operator delete(void* memory, std::nothrow_t const&) noexcept {
  std::free(memory);
}

void operator delete[](void* memory, std::nothrow_t const&) noexcept {
  std::free(memory);
}

void operator delete(void* memory, std::align_val_t, std::nothrow_t const&) noexcept {
  std::free(memory);
}

void operator delete[](void* memory, std::align_val_t, std::nothrow_t const&) noexcept {
  std::free(memory);
}
