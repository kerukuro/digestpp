/*
This code is written by kerukuro and released into public domain.
*/

#ifndef DIGESTPP_PROVIDERS_BLAKE3_CONSTANTS_HPP
#define DIGESTPP_PROVIDERS_BLAKE3_CONSTANTS_HPP

#include <cstdint>

namespace digestpp
{

namespace detail
{

template<typename T>
struct blake3_constants
{
	static const uint32_t IV[8];

	static const uint32_t CHUNK_START         = 1u << 0;
	static const uint32_t CHUNK_END           = 1u << 1;
	static const uint32_t PARENT              = 1u << 2;
	static const uint32_t ROOT                = 1u << 3;
	static const uint32_t KEYED_HASH          = 1u << 4;
	static const uint32_t DERIVE_KEY_CONTEXT  = 1u << 5;
	static const uint32_t DERIVE_KEY_MATERIAL = 1u << 6;
};

template<typename T>
const uint32_t blake3_constants<T>::IV[8] = {
	0x6A09E667u, 0xBB67AE85u, 0x3C6EF372u, 0xA54FF53Au,
	0x510E527Fu, 0x9B05688Cu, 0x1F83D9ABu, 0x5BE0CD19u
};

} // namespace detail

} // namespace digestpp

#endif // DIGESTPP_PROVIDERS_BLAKE3_CONSTANTS_HPP
