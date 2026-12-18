/*
This code is written by kerukuro and released into public domain.
*/

#ifndef DIGESTPP_DETAIL_FUNCTIONS_HPP
#define DIGESTPP_DETAIL_FUNCTIONS_HPP

#include <cstddef>

#include <array>
#include <cstdint>
#include <cstring>
#include <string>

#ifndef DIGESTPP_BIG_ENDIAN
#  if defined(__BYTE_ORDER__) && defined(__ORDER_BIG_ENDIAN__) && defined(__ORDER_LITTLE_ENDIAN__)
#    if __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
#      define DIGESTPP_BIG_ENDIAN 1
#    elif __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
#      define DIGESTPP_BIG_ENDIAN 0
#    else
#      error "Unsupported byte order (mixed/PDP endianness is not supported)"
#    endif
#  elif defined(__BIG_ENDIAN__) || defined(__ARMEB__) || defined(__THUMBEB__) || defined(__AARCH64EB__) \
     || defined(_MIPSEB) || defined(__MIPSEB) || defined(__MIPSEB__) \
     || defined(__s390__) || defined(__s390x__) || defined(__sparc) || defined(__sparc__) \
     || defined(_POWER) || defined(__powerpc__) || defined(__ppc__)
#    if defined(__LITTLE_ENDIAN__) || defined(__LITTLE_ENDIAN)
#      define DIGESTPP_BIG_ENDIAN 0
#    else
#      define DIGESTPP_BIG_ENDIAN 1
#    endif
#  else
#    define DIGESTPP_BIG_ENDIAN 0
#  endif
#endif

#ifndef DIGESTPP_CONSTANT_TIME
#  define DIGESTPP_CONSTANT_TIME 0
#endif

#if defined(__GNUC__) || defined(__clang__)
#  define DIGESTPP_ALWAYS_INLINE __attribute__((always_inline)) inline
#elif defined(_MSC_VER)
#  define DIGESTPP_ALWAYS_INLINE __forceinline
#else
#  define DIGESTPP_ALWAYS_INLINE inline
#endif

namespace digestpp
{
namespace detail
{

// Safely load a value of type T from a possibly unaligned byte buffer.
template<typename T>
DIGESTPP_ALWAYS_INLINE T load_unaligned(const unsigned char* src)
{
	T val;
	std::memcpy(&val, src, sizeof(T));
	return val;
}

// Byte-swap a 16-bit unsigned integer.
DIGESTPP_ALWAYS_INLINE uint16_t byteswap(uint16_t val)
{
    return static_cast<uint16_t>(((val & 0xffu) << 8) | ((val & 0xff00u) >> 8));
}

// Byte-swap a 32-bit unsigned integer.
DIGESTPP_ALWAYS_INLINE uint32_t byteswap(uint32_t val)
{
    return (((val & 0xff000000) >> 24) |
			((val & 0x00ff0000) >> 8) |
			((val & 0x0000ff00) << 8) |
			((val & 0x000000ff) << 24));
}

// Byte-swap a 64-bit unsigned integer.
DIGESTPP_ALWAYS_INLINE uint64_t byteswap(uint64_t val)
{
    return (((val & 0xff00000000000000ull) >> 56) |
			((val & 0x00ff000000000000ull) >> 40) |
			((val & 0x0000ff0000000000ull) >> 24) |
			((val & 0x000000ff00000000ull) >> 8) |
			((val & 0x00000000ff000000ull) << 8) |
			((val & 0x0000000000ff0000ull) << 24) |
			((val & 0x000000000000ff00ull) << 40) |
			((val & 0x00000000000000ffull) << 56));
}

#ifdef __APPLE__
DIGESTPP_ALWAYS_INLINE size_t byteswap(size_t val)
{
	switch(sizeof(size_t))
	{
		case sizeof(uint16_t):
			return (size_t)byteswap((uint16_t)val);

		case sizeof(uint32_t):
			return (size_t)byteswap((uint32_t)val);

		case sizeof(uint64_t):
			return (size_t)byteswap((uint64_t)val);
	}
}
#endif

// Convert between host byte order and little-endian byte order.
template<typename T>
DIGESTPP_ALWAYS_INLINE T to_le(T val)
{
#if DIGESTPP_BIG_ENDIAN
	return byteswap(val);
#else
	return val;
#endif
}

template<typename T>
DIGESTPP_ALWAYS_INLINE T from_le(T val)
{
#if DIGESTPP_BIG_ENDIAN
	return byteswap(val);
#else
	return val;
#endif
}

// Convert between host byte order and big-endian byte order.
template<typename T>
DIGESTPP_ALWAYS_INLINE T to_be(T val)
{
#if DIGESTPP_BIG_ENDIAN
	return val;
#else
	return byteswap(val);
#endif
}

template<typename T>
DIGESTPP_ALWAYS_INLINE T from_be(T val)
{
#if DIGESTPP_BIG_ENDIAN
	return val;
#else
	return byteswap(val);
#endif
}

// Safely load a little-endian integer of type T from a possibly unaligned byte buffer.
template<typename T>
DIGESTPP_ALWAYS_INLINE T load_le(const unsigned char* src)
{
#if DIGESTPP_BIG_ENDIAN
	return byteswap(load_unaligned<T>(src));
#else
	return load_unaligned<T>(src);
#endif
}

// Safely load a big-endian integer of type T from a possibly unaligned byte buffer.
template<typename T>
DIGESTPP_ALWAYS_INLINE T load_be(const unsigned char* src)
{
#if DIGESTPP_BIG_ENDIAN
	return load_unaligned<T>(src);
#else
	return byteswap(load_unaligned<T>(src));
#endif
}

// Safely store a little-endian integer of type T into a possibly unaligned byte buffer.
template<typename T>
DIGESTPP_ALWAYS_INLINE void store_le(unsigned char* dst, T val)
{
#if DIGESTPP_BIG_ENDIAN
	val = byteswap(val);
#endif
	std::memcpy(dst, &val, sizeof(T));
}

// Safely store a big-endian integer of type T into a possibly unaligned byte buffer.
template<typename T>
DIGESTPP_ALWAYS_INLINE void store_be(unsigned char* dst, T val)
{
#if !DIGESTPP_BIG_ENDIAN
	val = byteswap(val);
#endif
	std::memcpy(dst, &val, sizeof(T));
}

// Load count little-endian words of type T from byte buffer src into dst.
template<typename T>
DIGESTPP_ALWAYS_INLINE void load_le_block(T* dst, const unsigned char* src, size_t count)
{
#if DIGESTPP_BIG_ENDIAN
	for (size_t i = 0; i < count; ++i)
		dst[i] = load_le<T>(src + i * sizeof(T));
#else
	std::memcpy(dst, src, count * sizeof(T));
#endif
}

// Store byte_len bytes starting at byte_offset from little-endian word array src into dst.
template<typename T>
DIGESTPP_ALWAYS_INLINE void store_le_bytes(unsigned char* dst, const T* src, size_t byte_offset, size_t byte_len)
{
#if !DIGESTPP_BIG_ENDIAN
	if (byte_len)
		std::memcpy(dst, reinterpret_cast<const unsigned char*>(src) + byte_offset, byte_len);
#else
	if (!byte_len)
		return;
	size_t w = byte_offset / sizeof(T);
	size_t b = byte_offset % sizeof(T);
	size_t out = 0;
	if (b != 0)
	{
		size_t chunk = sizeof(T) - b;
		if (chunk >= byte_len)
		{
			unsigned char tmp[sizeof(T)];
			store_le<T>(tmp, src[w]);
			std::memcpy(dst, tmp + b, byte_len);
			return;
		}
		unsigned char tmp[sizeof(T)];
		store_le<T>(tmp, src[w++]);
		std::memcpy(dst, tmp + b, chunk);
		out = chunk;
	}
	if (byte_len >= sizeof(T))
	{
		while (out <= byte_len - sizeof(T))
		{
			store_le<T>(dst + out, src[w++]);
			out += sizeof(T);
		}
	}
	if (out < byte_len)
	{
		unsigned char tmp[sizeof(T)];
		store_le<T>(tmp, src[w]);
		std::memcpy(dst + out, tmp, byte_len - out);
	}
#endif
}

// Store byte_len bytes starting at byte_offset from big-endian word array src into dst
// without mutating src.
template<typename T>
DIGESTPP_ALWAYS_INLINE void store_be_bytes(unsigned char* dst, const T* src, size_t byte_offset, size_t byte_len)
{
#if DIGESTPP_BIG_ENDIAN
	if (byte_len)
		std::memcpy(dst, reinterpret_cast<const unsigned char*>(src) + byte_offset, byte_len);
#else
	size_t w = byte_offset / sizeof(T);
	size_t b = byte_offset % sizeof(T);
	size_t out = 0;
	if (b != 0)
	{
		while (out < byte_len && b < sizeof(T))
		{
			dst[out++] = static_cast<unsigned char>((src[w] >> (8 * (sizeof(T) - 1 - b))) & 0xffu);
			++b;
		}
		if (b == sizeof(T))
		{
			++w;
			b = 0;
		}
	}
	while (byte_len - out >= sizeof(T))
	{
		store_be<T>(dst + out, src[w++]);
		out += sizeof(T);
	}
	while (out < byte_len)
	{
		dst[out++] = static_cast<unsigned char>((src[w] >> (8 * (sizeof(T) - 1 - b))) & 0xffu);
		++b;
	}
#endif
}

// Rotate 32-bit unsigned integer to the right.
inline uint32_t rotate_right(uint32_t x, unsigned n)
{
	n &= 31u;
	return (x >> n) | (x << ((32u - n) & 31u));
}

// Rotate 32-bit unsigned integer to the left.
inline uint32_t rotate_left(uint32_t x, unsigned n)
{
	n &= 31u;
	return (x << n) | (x >> ((32u - n) & 31u));
}

// Rotate 64-bit unsigned integer to the right.
inline uint64_t rotate_right(uint64_t x, unsigned n)
{
	n &= 63u;
	return (x >> n) | (x << ((64u - n) & 63u));
}

// Rotate 64-bit unsigned integer to the left.
inline uint64_t rotate_left(uint64_t x, unsigned n)
{
	n &= 63u;
	return (x << n) | (x >> ((64u - n) & 63u));
}

// Clear memory, suppressing compiler optimizations.
inline void zero_memory(void *v, size_t n)
{
	if (!n)
		return;
#if defined(__GNUC__) || defined(__clang__)
	std::memset(v, 0, n);
	__asm__ __volatile__("" : : "r"(v) : "memory");
#else
	void* (*const volatile memset_fn)(void*, int, size_t) = std::memset;
	memset_fn(v, 0, n);
#endif
}

// Clear memory occupied by an array, suppressing compiler optimizations.
template<typename T, size_t N>
inline void zero_memory(std::array<T, N>& ar)
{
	zero_memory(ar.data(), ar.size() * sizeof(T));
}

// Clear memory occupied by std::string (entire capacity when non-empty)
inline void zero_memory(std::string& s)
{
	if (!s.empty())
	{
		s.resize(s.capacity(), '\0');
		zero_memory(&s[0], s.size());
		s.clear();
	}
}

// RAII guard to zero a buffer on scope exit.
struct scoped_zero
{
	scoped_zero(void* p, size_t n) : ptr(p), len(n) {}
	~scoped_zero() { zero_memory(ptr, len); }
	void* ptr;
	size_t len;
};

// Prevent the compiler from reasoning about a value to introduce secret-dependent branches.
template<typename T>
DIGESTPP_ALWAYS_INLINE T ct_barrier(T val) noexcept
{
#if defined(__GNUC__) || defined(__clang__)
	__asm__ __volatile__("" : "+r"(val));
	return val;
#else
	volatile T v = val;
	return v;
#endif
}

// Convert a 4-bit nibble (0..15) to lowercase ASCII hex without branches or table lookups.
DIGESTPP_ALWAYS_INLINE char nibble_to_hex(uint32_t nibble) noexcept
{
	uint32_t mask = ct_barrier(static_cast<uint32_t>(9u - nibble)) >> 31;
	return static_cast<char>('0' + nibble + mask * 39u);
}

// Encode a byte buffer as a lowercase hexadecimal string (locale-independent, table-free).
inline std::string bytes_to_hex(const unsigned char* data, size_t len)
{
	std::string res(len * 2, '\0');
	for (size_t i = 0; i < len; ++i)
	{
		res[2 * i] = nibble_to_hex(static_cast<uint32_t>(data[i] >> 4));
		res[2 * i + 1] = nibble_to_hex(static_cast<uint32_t>(data[i] & 0x0fu));
	}
	return res;
}


} // namespace detail
} // namespace digestpp

#endif
