/*
This code is written by kerukuro and released into public domain.
*/

#ifndef DIGESTPP_MIXINS_PARALLELHASH_HPP
#define DIGESTPP_MIXINS_PARALLELHASH_HPP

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
 * \brief Defines additional public functions for ParallelHash family of algorithms.
 * \sa hasher, parallelhash128, parallelhash256, parallelhash128_xof, parallelhash256_xof
 */
template<typename T>
class parallelhash_mixin
{
public:
	/**
	 * \brief Set block size (in bytes) for parallel hashing
	 *
	 * Available when the block size is not fixed as a compile-time template parameter
	 * (i.e., for runtime `digestpp::parallelhash*` types).
	 *
	 * \param[in] block_size Block size in bytes (must be greater than 0)
	 * \throw std::runtime_error if block_size is 0
	 * \return Reference to hasher
	 */
	template<typename P = T, typename std::enable_if<!P::has_static_block_size>::type* = nullptr>
	inline hasher<T, mixin::parallelhash_mixin>& set_block_size(uint64_t block_size)
	{
		auto& ph = static_cast<hasher<T, mixin::parallelhash_mixin>&>(*this);
		ph.provider.set_block_size(block_size);
		ph.provider.init();
		return ph;
	}

	/**
	 * \brief Set customization from std::string
	 *
	 * \param[in] customization Customization string
	 * \return Reference to hasher
	 */
	inline hasher<T, mixin::parallelhash_mixin>& set_customization(const std::string& customization)
	{
		auto& ph = static_cast<hasher<T, mixin::parallelhash_mixin>&>(*this);
		ph.provider.set_customization(customization);
		ph.provider.init();
		return ph;
	}

	/**
	 * \brief Set customization from raw buffer
	 *
	 * \param[in] customization Pointer to customization bytes
	 * \param[in] customization_len Customization length (in bytes)
	 * \return Reference to hasher
	 */
	template<typename C, typename std::enable_if<detail::is_byte<C>::value>::type* = nullptr>
	inline hasher<T, mixin::parallelhash_mixin>& set_customization(const C* customization, size_t customization_len)
	{
		return set_customization(customization_len ? std::string(reinterpret_cast<const char*>(customization), customization_len) : std::string());
	}
};

} // namespace mixin

} // namespace digestpp

#endif // DIGESTPP_MIXINS_PARALLELHASH_HPP
