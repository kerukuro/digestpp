/*
This code is written by kerukuro and released into public domain.
*/

#ifndef DIGESTPP_ALGORITHM_BLAKE3_HPP
#define DIGESTPP_ALGORITHM_BLAKE3_HPP

#include "../hasher.hpp"
#include "detail/blake3_provider.hpp"
#include "mixin/blake3_mixin.hpp"

namespace digestpp
{

/**
 * @defgroup BLAKE3 BLAKE3
 * @brief BLAKE3 Algorithm
 * @{
 */

/**
 * @brief BLAKE3 extendable output function
 *
 * High-performance cryptographic hash and extendable output function (XOF) based on a
 * binary Merkle tree of 1 KiB chunks with a 7-round BLAKE2s-derived compression function.
 *
 * BLAKE3 deliberately reduces the number of rounds from 10 (BLAKE2s) and 14 (original BLAKE-256)
 * to 7 rounds, and targets a 128-bit security level. The round reduction was based on the
 * argument that BLAKE2s's 10 rounds were overly conservative relative to known cryptanalysis.
 * However, users should be aware this is a performance-vs-security trade-off, not a pure
 * improvement. For a larger security margin or 256-bit security, consider SHA-3, SHAKE256,
 * or original BLAKE.
 *
 * Designed by Jack O'Connor, Jean-Philippe Aumasson, Samuel Neves, and Zooko Wilcox-O'Hearn.
 *
 * BLAKE3 provides 128-bit security and supports three mutually exclusive domain-separated modes:
 * - **Default (unkeyed) hashing**: standard BLAKE3 output (32 bytes is the conventional default length)
 * - **Keyed hashing / MAC**: call `set_key()` with a 32-byte key
 * - **Key derivation (KDF)**: call `set_context()` with a hardcoded, application-specific context string
 *
 * Unlike BLAKE2, KMAC, and ParallelHash, BLAKE3 does not domain-separate outputs of different lengths;
 * shorter outputs are always prefixes of longer ones. Therefore BLAKE3 is provided as an XOF
 * (`squeeze()` / `hexsqueeze()`), and supports random-access seeking via `seek()`.
 *
 * When compiled with OpenMP enabled (`-fopenmp` / `/openmp`), full 1 KiB chunks are hashed
 * in parallel across multiple threads.
 *
 * @xof
 *
 * @throw std::runtime_error if `set_key()` is called with a key length other than 32 bytes,
 * if both `set_key()` and `set_context()` are set without calling `reset(true)`, or if
 * `absorb()` is called after `squeeze()` or `seek()`
 *
 * **Optional parameters:**
 * - `set_key()` - 32-byte key for keyed hashing / MAC mode (mutually exclusive with `set_context()`)
 * - `set_context()` - Context string for key derivation mode (mutually exclusive with `set_key()`)
 * - `seek()` - Seek to an arbitrary byte offset in the XOF output stream
 *
 * @mixinparams key, context
 *
 * @mixin{mixin::blake3_mixin}
 *
 * @par Example:
 * @code // Absorb a string and squeeze 32 bytes of BLAKE3 output
 * digestpp::blake3 hasher;
 * hasher.absorb("The quick brown fox jumps over the lazy dog");
 * std::cout << hasher.hexsqueeze(32) << '\n';
 * @endcode
 *
 * @par Example output:
 * @code 2f1514181aadccd913abd94cfa592701a5686ab23f8df1dff1b74710febc6d4a
 * @endcode
 *
 * @sa hasher, mixin::blake3_mixin, blake2s, blake2b, k12
 */
typedef hasher<detail::blake3_provider, mixin::blake3_mixin> blake3;

/** @} */ // End of BLAKE3 group

} // namespace digestpp

#endif // DIGESTPP_ALGORITHM_BLAKE3_HPP
