#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <type_traits>

namespace fc27 {

// Single-writer, multi-reader snapshot. The payload moves as atomic words so the
// 1000 Hz thread and the UI never take a mutex and never allocate.
template <typename T>
class Seqlock {
 public:
  static_assert(std::is_trivially_copyable_v<T>);

  Seqlock() { store(T{}); }

  explicit Seqlock(const T& initial) { store(initial); }

  Seqlock(const Seqlock&) = delete;
  Seqlock& operator=(const Seqlock&) = delete;

  void store(const T& value) noexcept {
    uint64_t raw[kWords]{};
    std::memcpy(raw, &value, sizeof(T));
    const uint32_t begin = sequence_.load(std::memory_order_relaxed);
    sequence_.store(begin + 1, std::memory_order_release);
    for (std::size_t i = 0; i < kWords; ++i) {
      words_[i].store(raw[i], std::memory_order_relaxed);
    }
    sequence_.store(begin + 2, std::memory_order_release);
  }

  T load() const noexcept {
    uint64_t raw[kWords]{};
    for (int attempt = 0; attempt < 64; ++attempt) {
      const uint32_t begin = sequence_.load(std::memory_order_acquire);
      if ((begin & 1u) != 0u) {
        continue;
      }
      for (std::size_t i = 0; i < kWords; ++i) {
        raw[i] = words_[i].load(std::memory_order_relaxed);
      }
      const uint32_t end = sequence_.load(std::memory_order_acquire);
      if (begin == end) {
        T value{};
        std::memcpy(&value, raw, sizeof(T));
        return value;
      }
    }
    T value{};
    std::memcpy(&value, raw, sizeof(T));
    return value;
  }

  uint32_t sequence() const noexcept {
    return sequence_.load(std::memory_order_acquire) & ~uint32_t{1};
  }

 private:
  static constexpr std::size_t kWords = (sizeof(T) + sizeof(uint64_t) - 1) / sizeof(uint64_t);

  std::atomic<uint32_t> sequence_{0};
  std::atomic<uint64_t> words_[kWords]{};
};

}  // namespace fc27
