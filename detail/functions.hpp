/*
This code is written by kerukuro and released into public domain.
*/

#ifndef DIGESTPP_DETAIL_FUNCTIONS_HPP
#define DIGESTPP_DETAIL_FUNCTIONS_HPP

#include <array>
#include <cstdint>
#include <cstring>
#include <string>

namespace digestpp
{
namespace detail
{

// Safely load a value of type T from a possibly unaligned byte buffer.
template<typename T>
inline T load_unaligned(const unsigned char* src)
{
	T val;
	std::memcpy(&val, src, sizeof(T));
	return val;
}

// Byte-swap a 16-bit unsigned integer.
inline uint16_t byteswap(uint16_t val)
{
    return ((val & 0xff) << 8) | ((val & 0xff00) >> 8);
}

// Byte-swap a 32-bit unsigned integer.
inline uint32_t byteswap(uint32_t val)
{
    return (((val & 0xff000000) >> 24) |
			((val & 0x00ff0000) >> 8) |
			((val & 0x0000ff00) << 8) |
			((val & 0x000000ff) << 24));
}

// Byte-swap a 64-bit unsigned integer.
inline uint64_t byteswap(uint64_t val)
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
inline size_t byteswap(size_t val)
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
inline void zero_memory(void *v, size_t n) {
	volatile unsigned char *p = static_cast<volatile unsigned char *>(v);
	while (n--) {
		*p++ = 0;
	}
}

// Clear memory occupied by an array, suppressing compiler optimizations.
template<typename T, size_t N>
inline void zero_memory(std::array<T, N>& ar)
{
	zero_memory(ar.data(), ar.size() * sizeof(T));
}

// Clear memory occupied by std::string (entire capacity)
inline void zero_memory(std::string& s)
{
	if (s.capacity())
	{
		s.resize(s.capacity(), '\0');
		zero_memory(&s[0], s.size());
	}
	s.clear();
}

// RAII guard to zero a buffer on scope exit.
struct scoped_zero
{
	scoped_zero(void* p, size_t n) : ptr(p), len(n) {}
	~scoped_zero() { zero_memory(ptr, len); }
	void* ptr;
	size_t len;
};


} // namespace detail
} // namespace digestpp

#endif
