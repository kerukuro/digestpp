/*
This code is written by kerukuro and released into public domain.
*/

#ifndef DIGESTPP_HASHER_HPP
#define DIGESTPP_HASHER_HPP

#include <string>
#include <array>
#include <algorithm>
#include <vector>
#include <iterator>
#include <sstream>
#include <cstring>
#include <iomanip>
#include <cstdint>

#include "detail/functions.hpp"
#include "detail/traits.hpp"
#include "detail/stream_width_fixer.hpp"
#include "algorithm/mixin/null_mixin.hpp"
#include <cstddef>
#include <stdexcept>
#include <type_traits>

namespace digestpp
{

/**
 * \brief Main class template implementing the public API for hashing
 *
 * Individual hash functions are defined by typedefs.
 * See \ref digestpp namespace description for description of supported hash functions with usage examples.
 *
 * \param HashProvider A class implementing the algorithm via traditional init/update/final interface.
 * \param Mixin A class template which can be used to inject additional functions to the public API of the hasher.
 *
 * \sa digestpp
 */
template<class HashProvider, template <class> class Mixin = mixin::null_mixin>
class hasher : public Mixin<HashProvider>
{
	public:

	/**
	 * \brief Default constructor
	 *
	 * \available_if
	 * * HashProvider is a hash function with fixed output size, OR
	 * * HashProvider is a hash function with sensible default output size, OR
	 * * HashProvider is an extendable output function (XOF)
	 */
	template<typename H=HashProvider, typename std::enable_if<std::is_default_constructible<H>::value>::type* = nullptr>
	hasher()
	{
		provider.init();
	}

	/**
	 * \brief Constructor with hash size parameter
	 *
	 * Supported output sizes for each algorithm are listed in the description of corresponding typedef.
	 *
	 * \available_if * HashProvider supports multiple output sizes, AND
	 * * HashProvider is not an extendable output function (XOF)
	 *
	 * \param[in] hashsize Desired output digest size (in bits).
	 * \throw std::runtime_error if the requested output size is not supported by the algorithm.
	 */
	template<typename H=HashProvider,
		typename std::enable_if<!detail::is_xof<H>::value && std::is_constructible<H, size_t>::value>::type* = nullptr>
	hasher(size_t hashsize) : provider(hashsize)
	{
		provider.init();
	}

	/**
	 * \brief Absorbs bytes from a C-style pointer to character buffer
	 * \param[in] data Pointer to data to absorb
	 * \param[in] len Size of data to absorb (in bytes)
	 * \return Reference to *this
	 *
	 * @par Example:
	 * @code // Calculate SHA-512/256 digest of a C array and output it in hex format
	 * unsigned char c[32];
	 * std::iota(c, c + sizeof(c), 0);
	 * cout << digestpp::sha512(256).absorb(c, sizeof(c)).hexdigest() << std::endl;
	 * @endcode
	 */
	template<typename T, typename std::enable_if<detail::is_byte<T>::value>::type* = nullptr>
	inline hasher& absorb(const T* data, size_t len)
	{
		provider.update(reinterpret_cast<const unsigned char*>(data), len);
		return *this;
	}

	/**
	 * \brief Absorbs bytes from a C++ style array to character buffer
	 * \param[in] arr Array to data to absorb
	 * \return Reference to *this
	 *
	 * @par Example:
	 * @code // Calculate SHA-512/256 digest of a C array and output it in hex format
	 * std::array<unsigned char, 32> c;
	 * std::iota(c.data(), c.size(), 0);
	 * cout << digestpp::sha512(256).absorb(c).hexdigest() << std::endl;
	 * @endcode
	 */
	template<typename T, size_t N, typename std::enable_if<detail::is_byte<T>::value>::type* = nullptr>
	inline hasher& absorb(const std::array<T, N>& arr)
	{
		return absorb(arr.data(), arr.size());
	}

	/**
	 * \brief Absorbs bytes from std::basic_string
	 * \param[in] str String to absorb
	 * \return Reference to *this
	 */
	template<typename T,
		typename std::enable_if<detail::is_byte<T>::value && !std::is_same<T, std::string::value_type>::value>::type* = nullptr>
	inline hasher& absorb(const std::basic_string<T>& str)
	{
		if (!str.empty())
			provider.update(reinterpret_cast<const unsigned char*>(&str[0]), str.size());
		return *this;
	}

	/**
	 * \brief Absorbs bytes from std::string
	 * \param[in] str String to absorb
	 * \return Reference to *this
	 * @par Example:
	 * @code // Calculate BLAKE2b-256 digest from an std::string and output it in hex format
	 * std::string str = "The quick brown fox jumps over the lazy dog";
	 * std::cout << digestpp::blake2b(256).absorb(str).hexdigest() << std::endl;
	 * @endcode
	 */
	inline hasher& absorb(const std::string& str)
	{
		if (!str.empty())
			provider.update(reinterpret_cast<const unsigned char*>(&str[0]), str.size());
		return *this;
	}

	/**
	 * \brief Absorbs bytes from std::istream
	 * \param[in] istr Stream to absorb
	 * \throw std::runtime_error if a stream error occurs (badbit, or failbit without eofbit)
	 * \return Reference to *this
	 * @par Example:
	 * @code // Calculate SHA-256 digest of a file and output it in hex format
	 * std::ifstream file("filename", std::ios_base::in|std::ios_base::binary);
	 * std::cout << digestpp::sha256().absorb(file).hexdigest() << std::endl;
	 * @endcode
	 */
	template<typename T, typename std::enable_if<detail::is_byte<T>::value>::type* = nullptr>
	inline hasher& absorb(std::basic_istream<T>& istr)
	{
		if (istr.bad() || (istr.fail() && !istr.eof()))
			throw std::runtime_error("stream read error");

		const int tmp_buffer_size = 65536;
		unsigned char buffer[tmp_buffer_size];
		detail::scoped_zero guard(buffer, sizeof(buffer));
		while (istr.read(reinterpret_cast<T*>(buffer), sizeof(buffer)))
		{
			provider.update(buffer, sizeof(buffer));
		}
		if (istr.bad() || (istr.fail() && !istr.eof()))
			throw std::runtime_error("stream read error");

		std::streamsize gcount = istr.gcount();
		if (gcount > 0)
		{
			provider.update(buffer, static_cast<size_t>(gcount));
		}
		return *this;
	}

	/**
	 * \brief Absorbs bytes from an iterator sequence
	 * \param[in] begin Begin iterator
	 * \param[in] end End iterator
	 * \return Reference to *this
	 *
	 * @par Example:
	 * @code // Calculate SHA-512 digest of a vector and output it in hex format
     * std::vector<unsigned char> v(100);
	 * std::iota(v.begin(), v.end(), 0);
	 * std::cout << digestpp::sha512().absorb(v.begin(), v.end()).hexdigest() << std::endl;
	 * @endcode
	 */
	template<typename IT,
		typename std::enable_if<detail::is_byte<
			typename std::remove_cv<typename std::iterator_traits<IT>::value_type>::type>::value>::type* = nullptr>
	inline hasher& absorb(IT begin, IT end)
	{
		while (begin != end)
		{
			unsigned char byte = static_cast<unsigned char>(*begin++);
			provider.update(&byte, 1);
		}
		return *this;
	}

	/**
	 * \brief Squeeze bytes into user-provided preallocated buffer.
	 *
	 * After each invocation of this function the internal state of the hasher changes
	 * so that the next call will generate different (additional) output bytes.
	 * To reset the state and start new digest calculation, use \ref reset function.
	 *
	 * \available_if HashProvider is an extendable output function (XOF)
	 *
	 * \param[out] buf Buffer to squeeze data to; must be of byte type (char, unsigned char or signed char)
	 * \param[in] len Size of data to squeeze (in bytes)
	 */
	template<typename T, typename H=HashProvider,
		typename std::enable_if<detail::is_byte<T>::value && detail::is_xof<H>::value>::type* = nullptr>
	inline void squeeze(T* buf, size_t len)
	{
		if (!len)
			return;
		provider.squeeze(reinterpret_cast<unsigned char*>(buf), len);
	}

	/**
	 * \brief Squeeze bytes into user-provided preallocated buffer.
	 *
	 * After each invocation of this function the internal state of the hasher changes
	 * so that the next call will generate different (additional) output bytes.
	 * To reset the state and start new digest calculation, use \ref reset function.
	 *
	 * \available_if HashProvider is an extendable output function (XOF)
	 *
	 * \param[out] arr Buffer to squeeze data to; must be of byte type (char, unsigned char or signed char)
	 */
	template<typename T, size_t N, typename H=HashProvider,
		typename std::enable_if<detail::is_byte<T>::value && detail::is_xof<H>::value>::type* = nullptr>
	inline void squeeze(T(&arr)[N])
	{
		squeeze(arr, N);
	}

	/**
	 * \brief Squeeze bytes into user-provided preallocated buffer.
	 *
	 * After each invocation of this function the internal state of the hasher changes
	 * so that the next call will generate different (additional) output bytes.
	 * To reset the state and start new digest calculation, use \ref reset function.
	 *
	 * \available_if HashProvider is an extendable output function (XOF)
	 *
	 * \param[out] arr Buffer to squeeze data to; must be of byte type (char, unsigned char or signed char)
	 */
	template<typename T, size_t N, typename H=HashProvider,
		typename std::enable_if<detail::is_byte<T>::value && detail::is_xof<H>::value>::type* = nullptr>
	inline void squeeze(std::array<T, N>& arr)
	{
		squeeze(arr.data(), arr.size());
	}

	/**
	 * \brief Squeeze bytes into an output iterator.
	 *
	 * After each invocation of this function the internal state of the hasher changes
	 * so that the next call will generate different (additional) output bytes.
	 * To reset the state and start new digest calculation, use \ref reset function.
	 *
	 * \available_if HashProvider is an extendable output function (XOF)
	 *
	 * \param[in] len Size of data to squeeze (in bytes)
	 * \param[out] it output iterator to a byte container
	 * @par Example:
	 * @code // Generate long output using SHAKE-256 extendable output function using multiple calls to squeeze()
	 * std::vector<unsigned char> v;
	 * digestpp::shake256 xof;
	 * xof.absorb("The quick brown fox jumps over the lazy dog");
	 * xof.squeeze(1000, back_inserter(v));
	 * xof.squeeze(1000, back_inserter(v));
	 * xof.squeeze(1000, back_inserter(v));
	 * std::cout << "Squeezed " << v.size() << " bytes." << std::endl;
	 * @endcode
	 */
	template<typename OI, typename H=HashProvider, typename std::enable_if<detail::is_xof<H>::value>::type* = nullptr>
	inline void squeeze(size_t len, OI it)
	{
		if (!len)
			return;
		std::vector<unsigned char> hash(len);
		detail::scoped_zero guard(hash.data(), hash.size());
		provider.squeeze(&hash[0], len);
		std::copy(hash.begin(), hash.end(), it);
	}

	/**
	 * \brief Squeeze bytes and return them as a hex string.
	 *
	 * After each invocation of this function the internal state of the hasher changes
	 * so that the next call will generate different (additional) output bytes.
	 * To reset the state and start new digest calculation, use \ref reset function.
	 *
	 * \available_if HashProvider is an extendable output function (XOF)
	 *
	 * \param[in] len Size of data to squeeze (in bytes)
	 * \return Calculated digest as a hexademical string
	 * @par Example:
	 * @code // Generate 64-byte digest using customizable cSHAKE-256 algorithm and print it in hex format
	 * digestpp::cshake256 xof;
	 * xof.set_customization("My Customization");
	 * std::cout << xof.absorb("The quick brown fox jumps over the lazy dog").hexsqueeze(64) << std::endl;
	 * @endcode
	 */
	template<typename H=HashProvider, typename std::enable_if<detail::is_xof<H>::value>::type* = nullptr>
	inline std::string hexsqueeze(size_t len)
	{
		if (!len)
			return std::string();
		std::vector<unsigned char> hash(len);
		detail::scoped_zero guard(hash.data(), hash.size());
		provider.squeeze(hash.data(), len);
		return detail::bytes_to_hex(hash.data(), len);
	}

	/**
	 * \brief Output binary digest into user-provided preallocated buffer.
	 *
	 * This function does not change the state of the hasher and can be called multiple times, producing the same result.
	 * To reset the state and start new digest calculation, use \ref reset function.
	 *
	 * \available_if HashProvider is a hash function (not XOF)
	 *
	 * \param[out] buf Buffer to squeeze data to; must be of byte type (char, unsigned char or signed char)
	 * \param[in] len Size of the buffer
	 * \throw std::runtime_error if the buffer size is not enough to fit the calculated digest
	 * (fixed by the algorithm or specified in the hasher constructor).
	 * @par Example:
	 * @code // Output binary digest to a raw C array
	 * unsigned char buf[32];
	 * digestpp::sha3(256).absorb("The quick brown fox jumps over the lazy dog").digest(buf, sizeof(buf));
	 * @endcode
	 */
	template<typename T, typename H=HashProvider,
		typename std::enable_if<detail::is_byte<T>::value && !detail::is_xof<H>::value>::type* = nullptr>
	inline void digest(T* buf, size_t len) const
	{
		if (!buf)
			throw std::runtime_error("Null buffer");

		if (len < provider.hash_size() / 8)
			throw std::runtime_error("Invalid buffer size");

		HashProvider copy(provider);
		copy.final(reinterpret_cast<unsigned char*>(buf));
	}

	/**
	 * \brief Write binary digest into an output iterator.
	 *
	 * This function does not change the state of the hasher and can be called multiple times, producing the same result.
	 * To reset the state and start new digest calculation, use \ref reset function.
	 *
	 * \available_if HashProvider is a hash function (not XOF)
	 *
	 * \param[out] it Output iterator to a byte container.
	 * @par Example:
	 * @code // Output binary SHA3-256 digest to a vector
	 * vector<unsigned char> v;
	 * digestpp::sha3(256).absorb("The quick brown fox jumps over the lazy dog").digest(back_inserter(v));
	 * @endcode
	 */
	template<typename OI, typename H=HashProvider, typename std::enable_if<!detail::is_xof<H>::value>::type* = nullptr>
	inline void digest(OI it) const
	{
		HashProvider copy(provider);
		std::vector<unsigned char> hash(provider.hash_size() / 8);
		detail::scoped_zero guard(hash.data(), hash.size());
		copy.final(&hash[0]);
		std::copy(hash.begin(), hash.end(), it);
	}

	/**
	 * \brief Return hex digest of absorbed data.
	 *
	 * This function does not change the state of the hasher and can be called multiple times, producing the same result.
	 * To reset the state and start new digest calculation, use \ref reset function.
	 *
	 * \available_if HashProvider is a hash function (not XOF)
	 *
	 * \return Calculated digest as a hexademical string
	 * @par Example:
	 * @code // Calculate BLAKE2b digest from a double quoted string and output it in hex format
	 * std::cout << digestpp::blake2b().absorb("The quick brown fox jumps over the lazy dog").hexdigest() << std::endl;
	 * @endcode
	 */
	template<typename H=HashProvider, typename std::enable_if<!detail::is_xof<H>::value>::type* = nullptr>
	inline std::string hexdigest() const
	{
		size_t len = provider.hash_size() / 8;
		if (len <= 64)
		{
			unsigned char hash[64];
			detail::scoped_zero guard(hash, len);
			digest(hash, len);
			return detail::bytes_to_hex(hash, len);
		}
		std::vector<unsigned char> hash(len);
		detail::scoped_zero guard(hash.data(), hash.size());
		digest(hash.data(), len);
		return detail::bytes_to_hex(hash.data(), len);
	}

	/**
	 * \brief Reset the hasher state to start new digest computation.
	 *
	 * \param[in] resetParameters if true, also clear optional parameters (personalization, salt, etc)
	 */
	inline void reset(bool resetParameters = false)
	{
		if (resetParameters)
			provider.clear();
		provider.init();
	}

private:
	friend Mixin<HashProvider>;
	HashProvider provider;
};

/**
 * \brief Compare two byte buffers of equal length in constant time.
 *
 * Compares all \p len bytes without early exit to avoid timing side channels
 * when verifying MACs or cryptographic digests.
 *
 * \param[in] a Pointer to the first byte buffer (char, signed char, or unsigned char)
 * \param[in] b Pointer to the second byte buffer (char, signed char, or unsigned char)
 * \param[in] len Number of bytes to compare
 * \return true if both buffers contain identical bytes (or if \p len is 0), false otherwise
 */
template<typename T, typename std::enable_if<detail::is_byte<T>::value>::type* = nullptr>
inline bool constant_time_equal(const T* a, const T* b, size_t len) noexcept
{
	if (!len)
		return true;
	if (!a || !b)
		return false;
	uint32_t diff = 0;
	for (size_t i = 0; i < len; ++i)
		diff |= static_cast<uint32_t>(static_cast<unsigned char>(a[i]) ^ static_cast<unsigned char>(b[i]));
	diff = detail::ct_barrier(diff);
	return static_cast<bool>((~diff & (diff - 1u)) >> 31);
}

/**
 * \brief Compare two byte strings in constant time (with respect to their contents).
 *
 * Returns false immediately if the string lengths differ; otherwise compares all
 * bytes without early exit.
 *
 * \param[in] a First string (e.g., hex or binary digest)
 * \param[in] b Second string
 * \return true if the strings have equal length and identical contents, false otherwise
 */
template<typename T, typename std::enable_if<detail::is_byte<T>::value>::type* = nullptr>
inline bool constant_time_equal(const std::basic_string<T>& a, const std::basic_string<T>& b) noexcept
{
	if (a.size() != b.size())
		return false;
	return constant_time_equal(a.data(), b.data(), a.size());
}

/**
 * \brief Compare two byte vectors in constant time (with respect to their contents).
 *
 * Returns false immediately if the vector sizes differ; otherwise compares all
 * bytes without early exit.
 *
 * \param[in] a First byte vector
 * \param[in] b Second byte vector
 * \return true if the vectors have equal size and identical contents, false otherwise
 */
template<typename T, typename std::enable_if<detail::is_byte<T>::value>::type* = nullptr>
inline bool constant_time_equal(const std::vector<T>& a, const std::vector<T>& b) noexcept
{
	if (a.size() != b.size())
		return false;
	return constant_time_equal(a.data(), b.data(), a.size());
}

/**
 * \brief Compare two fixed-size byte arrays in constant time.
 *
 * \param[in] a First byte array
 * \param[in] b Second byte array
 * \return true if both arrays contain identical bytes, false otherwise
 */
template<typename T, size_t N, typename std::enable_if<detail::is_byte<T>::value>::type* = nullptr>
inline bool constant_time_equal(const std::array<T, N>& a, const std::array<T, N>& b) noexcept
{
	return constant_time_equal(a.data(), b.data(), N);
}


} // namespace digestpp

#endif // DIGESTPP_HASHER_HPP
