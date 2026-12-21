/*
This code is written by kerukuro and released into public domain.
*/

#ifndef DIGESTPP_ALGORITHM_PARALLELHASH_HPP
#define DIGESTPP_ALGORITHM_PARALLELHASH_HPP

#include <cstddef>
#include <cstdint>
#include "../hasher.hpp"
#include "detail/parallelhash_provider.hpp"
#include "mixin/parallelhash_mixin.hpp"

namespace digestpp
{

/**
 * @defgroup ParallelHash ParallelHash
 * @brief ParallelHash Algorithms
 * @{
 */

/**
 * @brief ParallelHash128 in hash mode
 *
 * Parallelizable variable-length hash function with 128-bit security.
 * Specified in NIST SP 800-185.
 *
 * ParallelHash splits the input into contiguous blocks of `B` bytes, hashes each block
 * independently with SHAKE128 (256-bit output), and combines the resulting digests using
 * cSHAKE128. When compiled with OpenMP enabled (`-fopenmp` / `/openmp`), full blocks are
 * hashed in parallel across multiple threads.
 *
 * Use this variant when the required hash size is known in advance.
 * For unknown output size (streaming output), use \ref parallelhash128_xof.
 *
 * Note: NIST SP 800-185 does not standardize a default block size `B`.
 * This library defaults `B` to 8192 bytes (8 KiB); set `B` explicitly via `set_block_size()`
 * when interoperating with another implementation.
 *
 * @hash
 *
 * @outputsize arbitrary (any number of bits divisible by 8)
 *
 * @defaultsize none (must be specified)
 *
 * @throw std::runtime_error if the requested digest size is not divisible by 8 (full bytes),
 * or if `set_block_size(0)` is called
 *
 * **Optional parameters:**
 * - `set_block_size()` - Block size `B` in bytes (default: 8192, must be > 0)
 * - `set_customization()` - Domain separation string
 *
 * @mixinparams block_size, customization
 *
 * @mixin{mixin::parallelhash_mixin}
 *
 * @par Example:
 * @code // Output a 256-bit ParallelHash128 digest with block size B = 8192
 * digestpp::parallelhash128 hasher(256);
 * hasher.set_block_size(8192).set_customization("MyApp");
 * hasher.absorb("The quick brown fox jumps over the lazy dog");
 * std::cout << hasher.hexdigest() << '\n';
 * @endcode
 *
 * @par Example output:
 * @code 9913ca34958a4f8a4aa19d7d78a5fa86a4df20de9cff37718e9539c8f6d03259
 * @endcode
 *
 * @sa hasher, parallelhash128_xof, parallelhash256, mixin::parallelhash_mixin, digestpp::static_size::parallelhash128
 */
typedef hasher<detail::parallelhash_provider<128, false>, mixin::parallelhash_mixin> parallelhash128;

/**
 * @brief ParallelHash256 in hash mode
 *
 * Parallelizable variable-length hash function with 256-bit security.
 * Specified in NIST SP 800-185.
 *
 * ParallelHash splits the input into contiguous blocks of `B` bytes, hashes each block
 * independently with SHAKE256 (512-bit output), and combines the resulting digests using
 * cSHAKE256. When compiled with OpenMP enabled (`-fopenmp` / `/openmp`), full blocks are
 * hashed in parallel across multiple threads.
 *
 * Use this variant when the required hash size is known in advance.
 * For unknown output size (streaming output), use \ref parallelhash256_xof.
 *
 * Note: NIST SP 800-185 does not standardize a default block size `B`.
 * This library defaults `B` to 8192 bytes (8 KiB); set `B` explicitly via `set_block_size()`
 * when interoperating with another implementation.
 *
 * @hash
 *
 * @outputsize arbitrary (any number of bits divisible by 8)
 *
 * @defaultsize none (must be specified)
 *
 * @throw std::runtime_error if the requested digest size is not divisible by 8 (full bytes),
 * or if `set_block_size(0)` is called
 *
 * **Optional parameters:**
 * - `set_block_size()` - Block size `B` in bytes (default: 8192, must be > 0)
 * - `set_customization()` - Domain separation string
 *
 * @mixinparams block_size, customization
 *
 * @mixin{mixin::parallelhash_mixin}
 *
 * @par Example:
 * @code // Output a 512-bit ParallelHash256 digest with block size B = 8192
 * digestpp::parallelhash256 hasher(512);
 * hasher.set_block_size(8192).set_customization("MyApp");
 * hasher.absorb("The quick brown fox jumps over the lazy dog");
 * std::cout << hasher.hexdigest() << '\n';
 * @endcode
 *
 * @par Example output:
 * @code 849cc49dec584af4864ea3a8b9d506d8c3dd4c94d6ca70a440f87b67f9edd2f6f01268849c6c006241301f0a5243f5b7e62cb3d2902b2b3f0badfebce3b9e07c
 * @endcode
 *
 * @sa hasher, parallelhash256_xof, parallelhash128, mixin::parallelhash_mixin, digestpp::static_size::parallelhash256
 */
typedef hasher<detail::parallelhash_provider<256, false>, mixin::parallelhash_mixin> parallelhash256;

/**
 * @brief ParallelHash128 in XOF mode (ParallelHashXOF128)
 *
 * Specified in NIST SP 800-185.
 *
 * Extendable Output Function mode of ParallelHash128.
 * Use when the required output length is not known in advance or when streaming output is needed.
 *
 * Note: NIST SP 800-185 does not standardize a default block size `B`.
 * This library defaults `B` to 8192 bytes (8 KiB); set `B` explicitly via `set_block_size()`
 * when interoperating with another implementation.
 *
 * @xof
 *
 * **Optional parameters:**
 * - `set_block_size()` - Block size `B` in bytes (default: 8192, must be > 0)
 * - `set_customization()` - Domain separation string
 *
 * @mixinparams block_size, customization
 *
 * @mixin{mixin::parallelhash_mixin}
 *
 * @par Example:
 * @code // Absorb a string and squeeze 32 bytes using ParallelHashXOF128
 * digestpp::parallelhash128_xof xof;
 * xof.set_block_size(8192).absorb("The quick brown fox jumps over the lazy dog");
 * std::cout << xof.hexsqueeze(32) << '\n';
 * @endcode
 *
 * @par Example output:
 * @code b84188512dc278d6131f5e9db61ae60a2c1ed9abc4923059c0bebea2eac3da80
 * @endcode
 *
 * @sa hasher, parallelhash128, parallelhash256_xof, mixin::parallelhash_mixin, digestpp::static_size::parallelhash128_xof
 */
typedef hasher<detail::parallelhash_provider<128, true>, mixin::parallelhash_mixin> parallelhash128_xof;

/**
 * @brief ParallelHash256 in XOF mode (ParallelHashXOF256)
 *
 * Specified in NIST SP 800-185.
 *
 * Extendable Output Function mode of ParallelHash256 with 256-bit security strength.
 * Use when the required output length is not known in advance or when streaming output is needed.
 *
 * Note: NIST SP 800-185 does not standardize a default block size `B`.
 * This library defaults `B` to 8192 bytes (8 KiB); set `B` explicitly via `set_block_size()`
 * when interoperating with another implementation.
 *
 * @xof
 *
 * **Optional parameters:**
 * - `set_block_size()` - Block size `B` in bytes (default: 8192, must be > 0)
 * - `set_customization()` - Domain separation string
 *
 * @mixinparams block_size, customization
 *
 * @mixin{mixin::parallelhash_mixin}
 *
 * @par Example:
 * @code // Absorb a string and squeeze 64 bytes using ParallelHashXOF256
 * digestpp::parallelhash256_xof xof;
 * xof.set_block_size(8192).absorb("The quick brown fox jumps over the lazy dog");
 * std::cout << xof.hexsqueeze(64) << '\n';
 * @endcode
 *
 * @par Example output:
 * @code 597c863069244fd6124e67bc7f4ad075d504e7fd024a02613ccdd3001fe2a1fe32c3d7b69ad2f33176f96095afa740c8ceb3c9ff755bf83ed747370440b44358
 * @endcode
 *
 * @sa hasher, parallelhash256, parallelhash128_xof, mixin::parallelhash_mixin, digestpp::static_size::parallelhash256_xof
 */
typedef hasher<detail::parallelhash_provider<256, true>, mixin::parallelhash_mixin> parallelhash256_xof;

/** @} */ // End of ParallelHash group

namespace static_size
{

/**
 * @defgroup ParallelHash ParallelHash
 * @{
 */

/**
 * @brief ParallelHash128 in hash mode (static-size version)
 *
 * Variant of ParallelHash128 with output size `N` (in bits) and block size `B` (in bytes)
 * specified as compile-time template parameters. `set_block_size()` is disabled on this type.
 *
 * @hash
 *
 * @outputsize arbitrary (compile-time N, divisible by 8)
 *
 * **Optional parameters:**
 * - `set_customization()` - Domain separation string
 *
 * @mixinparams customization
 *
 * @mixin{mixin::parallelhash_mixin}
 *
 * @par Example:
 * @code // Output a 256-bit ParallelHash128 digest with compile-time block size B = 8192
 * digestpp::static_size::parallelhash128<256, 8192> hasher;
 * hasher.set_customization("MyApp");
 * hasher.absorb("The quick brown fox jumps over the lazy dog");
 * std::cout << hasher.hexdigest() << '\n';
 * @endcode
 *
 * @par Example output:
 * @code 9913ca34958a4f8a4aa19d7d78a5fa86a4df20de9cff37718e9539c8f6d03259
 * @endcode
 *
 * @sa hasher, digestpp::parallelhash128, parallelhash128_xof, mixin::parallelhash_mixin
 */
template<size_t N, uint64_t B = 8192>
using parallelhash128 = hasher<detail::parallelhash_provider<128, false, N, B, true>, mixin::parallelhash_mixin>;

/**
 * @brief ParallelHash256 in hash mode (static-size version)
 *
 * Variant of ParallelHash256 with output size `N` (in bits) and block size `B` (in bytes)
 * specified as compile-time template parameters. `set_block_size()` is disabled on this type.
 *
 * @hash
 *
 * @outputsize arbitrary (compile-time N, divisible by 8)
 *
 * **Optional parameters:**
 * - `set_customization()` - Domain separation string
 *
 * @mixinparams customization
 *
 * @mixin{mixin::parallelhash_mixin}
 *
 * @par Example:
 * @code // Output a 512-bit ParallelHash256 digest with compile-time block size B = 8192
 * digestpp::static_size::parallelhash256<512, 8192> hasher;
 * hasher.set_customization("MyApp");
 * hasher.absorb("The quick brown fox jumps over the lazy dog");
 * std::cout << hasher.hexdigest() << '\n';
 * @endcode
 *
 * @par Example output:
 * @code 849cc49dec584af4864ea3a8b9d506d8c3dd4c94d6ca70a440f87b67f9edd2f6f01268849c6c006241301f0a5243f5b7e62cb3d2902b2b3f0badfebce3b9e07c
 * @endcode
 *
 * @sa hasher, digestpp::parallelhash256, parallelhash256_xof, mixin::parallelhash_mixin
 */
template<size_t N, uint64_t B = 8192>
using parallelhash256 = hasher<detail::parallelhash_provider<256, false, N, B, true>, mixin::parallelhash_mixin>;

/**
 * @brief ParallelHashXOF128 with compile-time block size `B`
 *
 * Variant of ParallelHashXOF128 with block size `B` (in bytes) specified as a compile-time
 * template parameter. `set_block_size()` is disabled on this type.
 *
 * @xof
 *
 * **Optional parameters:**
 * - `set_customization()` - Domain separation string
 *
 * @mixinparams customization
 *
 * @mixin{mixin::parallelhash_mixin}
 *
 * @par Example:
 * @code // Absorb a string and squeeze 32 bytes with compile-time block size B = 8192
 * digestpp::static_size::parallelhash128_xof<8192> xof;
 * xof.absorb("The quick brown fox jumps over the lazy dog");
 * std::cout << xof.hexsqueeze(32) << '\n';
 * @endcode
 *
 * @par Example output:
 * @code b84188512dc278d6131f5e9db61ae60a2c1ed9abc4923059c0bebea2eac3da80
 * @endcode
 *
 * @sa hasher, digestpp::parallelhash128_xof, parallelhash128, mixin::parallelhash_mixin
 */
template<uint64_t B = 8192>
using parallelhash128_xof = hasher<detail::parallelhash_provider<128, true, 0, B, true>, mixin::parallelhash_mixin>;

/**
 * @brief ParallelHashXOF256 with compile-time block size `B`
 *
 * Variant of ParallelHashXOF256 with block size `B` (in bytes) specified as a compile-time
 * template parameter. `set_block_size()` is disabled on this type.
 *
 * @xof
 *
 * **Optional parameters:**
 * - `set_customization()` - Domain separation string
 *
 * @mixinparams customization
 *
 * @mixin{mixin::parallelhash_mixin}
 *
 * @par Example:
 * @code // Absorb a string and squeeze 64 bytes with compile-time block size B = 8192
 * digestpp::static_size::parallelhash256_xof<8192> xof;
 * xof.absorb("The quick brown fox jumps over the lazy dog");
 * std::cout << xof.hexsqueeze(64) << '\n';
 * @endcode
 *
 * @par Example output:
 * @code 597c863069244fd6124e67bc7f4ad075d504e7fd024a02613ccdd3001fe2a1fe32c3d7b69ad2f33176f96095afa740c8ceb3c9ff755bf83ed747370440b44358
 * @endcode
 *
 * @sa hasher, digestpp::parallelhash256_xof, parallelhash256, mixin::parallelhash_mixin
 */
template<uint64_t B = 8192>
using parallelhash256_xof = hasher<detail::parallelhash_provider<256, true, 0, B, true>, mixin::parallelhash_mixin>;

/** @} */ // End of ParallelHash group

} // namespace static_size

} // namespace digestpp

#endif // DIGESTPP_ALGORITHM_PARALLELHASH_HPP
