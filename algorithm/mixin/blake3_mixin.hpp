/*
This code is written by kerukuro and released into public domain.
*/

#ifndef DIGESTPP_MIXINS_BLAKE3_HPP
#define DIGESTPP_MIXINS_BLAKE3_HPP

#include <cstddef>
#include <cstdint>
#include <string>
#include <type_traits>
#include "../../hasher.hpp"

namespace digestpp
{

namespace mixin
{

/**
 * \brief Defines additional public functions for BLAKE3.
 * \sa hasher, blake3
 */
template<typename T>
class blake3_mixin
{
public:
	/**
	 * \brief Set 32-byte key for BLAKE3 keyed hashing mode from std::string
	 *
	 * Mutually exclusive with `set_context()`. Call `reset(true)` to switch modes.
	 *
	 * \param[in] key 32-byte secret key
	 * \throw std::runtime_error if key size is not 32 bytes or if a context is already set
	 * \return Reference to hasher
	 */
	inline hasher<T, mixin::blake3_mixin>& set_key(const std::string& key)
	{
		return set_key(key.data(), key.size());
	}

	/**
	 * \brief Set 32-byte key for BLAKE3 keyed hashing mode from raw buffer
	 *
	 * Mutually exclusive with `set_context()`. Call `reset(true)` to switch modes.
	 *
	 * \param[in] key Pointer to 32-byte key buffer
	 * \param[in] key_len Key length in bytes (must be 32)
	 * \throw std::runtime_error if key size is not 32 bytes or if a context is already set
	 * \return Reference to hasher
	 */
	template<typename C, typename std::enable_if<detail::is_byte<C>::value>::type* = nullptr>
	inline hasher<T, mixin::blake3_mixin>& set_key(const C* key, size_t key_len)
	{
		auto& h = static_cast<hasher<T, mixin::blake3_mixin>&>(*this);
		h.provider.set_key(reinterpret_cast<const unsigned char*>(key), key_len);
		h.provider.init();
		return h;
	}

	/**
	 * \brief Set context string for BLAKE3 key derivation mode from std::string
	 *
	 * The context string should be hardcoded, globally unique, and application-specific.
	 * Mutually exclusive with `set_key()`. Call `reset(true)` to switch modes.
	 *
	 * \param[in] context Context string (any length)
	 * \throw std::runtime_error if a key is already set
	 * \return Reference to hasher
	 */
	inline hasher<T, mixin::blake3_mixin>& set_context(const std::string& context)
	{
		return set_context(context.data(), context.size());
	}

	/**
	 * \brief Set context string for BLAKE3 key derivation mode from raw buffer
	 *
	 * The context string should be hardcoded, globally unique, and application-specific.
	 * Mutually exclusive with `set_key()`. Call `reset(true)` to switch modes.
	 *
	 * \param[in] context Pointer to context bytes
	 * \param[in] context_len Context length in bytes
	 * \throw std::runtime_error if a key is already set
	 * \return Reference to hasher
	 */
	template<typename C, typename std::enable_if<detail::is_byte<C>::value>::type* = nullptr>
	inline hasher<T, mixin::blake3_mixin>& set_context(const C* context, size_t context_len)
	{
		auto& h = static_cast<hasher<T, mixin::blake3_mixin>&>(*this);
		h.provider.set_context(reinterpret_cast<const unsigned char*>(context), context_len);
		h.provider.init();
		return h;
	}

	/**
	 * \brief Seek to an arbitrary byte offset in the BLAKE3 extendable output stream
	 *
	 * Finalizes the absorbed input (if not already finalized) and sets the output stream
	 * position so subsequent `squeeze()` / `hexsqueeze()` calls read starting at `byte_offset`.
	 * Calling `absorb()` after `seek()` throws `std::runtime_error`.
	 *
	 * \param[in] byte_offset Zero-based byte offset in the XOF output stream
	 * \return Reference to hasher
	 */
	inline hasher<T, mixin::blake3_mixin>& seek(uint64_t byte_offset)
	{
		auto& h = static_cast<hasher<T, mixin::blake3_mixin>&>(*this);
		h.provider.seek(byte_offset);
		return h;
	}
};

} // namespace mixin

} // namespace digestpp

#endif // DIGESTPP_MIXINS_BLAKE3_HPP
