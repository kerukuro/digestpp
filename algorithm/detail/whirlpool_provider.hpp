/*
This code is written by kerukuro and released into public domain.
*/

#ifndef DIGESTPP_PROVIDERS_WHIRLPOOL_HPP
#define DIGESTPP_PROVIDERS_WHIRLPOOL_HPP

#include "../../detail/functions.hpp"
#include "../../detail/absorb_data.hpp"
#include "constants/whirlpool_constants.hpp"
#if DIGESTPP_CONSTANT_TIME
#include "../../detail/ct_primitives.hpp"
#endif
#include <array>

namespace digestpp
{

namespace detail
{

namespace whirlpool_functions
{
#if DIGESTPP_CONSTANT_TIME
	static inline void box_E(
		uint64_t x0, uint64_t x1, uint64_t x2, uint64_t x3,
		uint64_t& y0, uint64_t& y1, uint64_t& y2, uint64_t& y3)
	{
		const uint64_t x01  = x0 & x1;
		const uint64_t x02  = x0 & x2;
		const uint64_t x12  = x1 & x2;
		const uint64_t t0   = x01 ^ x3;
		const uint64_t x023 = x02 & x3;
		y0 = ~(t0 ^ x02 ^ (x1 & x3) ^ x023);
		const uint64_t x013 = x01 & x3;
		y1 = t0 ^ x0 ^ x12 ^ x013 ^ x023;
		const uint64_t x123 = x12 & x3;
		const uint64_t t1   = x2 ^ (x0 & x3) ^ x023 ^ x123;
		y2 = t0 ^ t1;
		y3 = y1 ^ t1 ^ x1 ^ (x01 & x2) ^ (x2 & x3) ^ x023;
	}

	static inline void box_E_inv(
		uint64_t x0, uint64_t x1, uint64_t x2, uint64_t x3,
		uint64_t& y0, uint64_t& y1, uint64_t& y2, uint64_t& y3)
	{
		const uint64_t x01  = x0 & x1;
		const uint64_t x02  = x0 & x2;
		const uint64_t x12  = x1 & x2;
		const uint64_t x012 = x01 & x2;
		const uint64_t x13  = x1 & x3;
		const uint64_t x23  = x2 & x3;
		const uint64_t x013 = x01 & x3;
		const uint64_t t0   = x0 ^ x012;
		y0 = ~(t0 ^ x01 ^ x13 ^ x013);
		y3 = ~(t0 ^ x02 ^ x12 ^ x23);
		const uint64_t t1   = x3 ^ x13 ^ x23 ^ (x02 & x3);
		y1 = ~(t0 ^ x1 ^ x02 ^ x013 ^ t1 ^ (x12 & x3));
		y2 = ~(t0 ^ x01 ^ x2 ^ x12 ^ (x0 & x3) ^ t1);
	}

	static inline void box_R(
		uint64_t x0, uint64_t x1, uint64_t x2, uint64_t x3,
		uint64_t& y0, uint64_t& y1, uint64_t& y2, uint64_t& y3)
	{
		const uint64_t x01  = x0 & x1;
		const uint64_t x02  = x0 & x2;
		const uint64_t x12  = x1 & x2;
		const uint64_t x03  = x0 & x3;
		const uint64_t x23  = x2 & x3;
		const uint64_t x023 = x02 & x3;
		const uint64_t x123 = x12 & x3;
		const uint64_t t0   = x01 ^ x23;
		y0 = ~(x0 ^ x2 ^ t0 ^ x02 ^ x12 ^ (x01 & x2) ^ x3 ^ x023);
		const uint64_t x013 = x01 & x3;
		y1 = ~(x0 ^ x12 ^ x03 ^ (x1 & x3) ^ x013 ^ x023 ^ x123);
		const uint64_t t1   = x1 ^ t0 ^ x03;
		y2 = ~(t1 ^ x123);
		y3 = t1 ^ x0 ^ x2 ^ x12 ^ x013;
	}

	static inline void ct_whirlpool_sbox_bitsliced(uint64_t s[8])
	{
		uint64_t a0, a1, a2, a3;
		uint64_t b0, b1, b2, b3;
		uint64_t t0, t1, t2, t3;

		box_E(s[4], s[5], s[6], s[7], a0, a1, a2, a3);
		box_E_inv(s[0], s[1], s[2], s[3], b0, b1, b2, b3);
		box_R(a0 ^ b0, a1 ^ b1, a2 ^ b2, a3 ^ b3, t0, t1, t2, t3);
		box_E(a0 ^ t0, a1 ^ t1, a2 ^ t2, a3 ^ t3, s[4], s[5], s[6], s[7]);
		box_E_inv(b0 ^ t0, b1 ^ t1, b2 ^ t2, b3 ^ t3, s[0], s[1], s[2], s[3]);
	}

	// Parallel 8-bit rotate-left of byte b by b bits (b = 0..7) for bitsliced ShiftColumns.
	static DIGESTPP_ALWAYS_INLINE uint64_t rotl_bytes_01234567(uint64_t x)
	{
		// Stage 1: rotate bytes {1, 3, 5, 7} left by 1
		x = (x & 0x00ff00ff00ff00ffull)
			| ((x << 1) & 0xfe00fe00fe00fe00ull)
			| ((x >> 7) & 0x0100010001000100ull);
		// Stage 2: rotate bytes {2, 3, 6, 7} left by 2
		x = (x & 0x0000ffff0000ffffull)
			| ((x << 2) & 0xfcfc0000fcfc0000ull)
			| ((x >> 6) & 0x0303000003030000ull);
		// Stage 3: rotate bytes {4, 5, 6, 7} left by 4
		x = (x & 0x00000000ffffffffull)
			| ((x << 4) & 0xf0f0f0f000000000ull)
			| ((x >> 4) & 0x0f0f0f0f00000000ull);
		return x;
	}

	// Full-bitsliced Whirlpool round: SubBytes -> ShiftColumns -> MixRows (single-accumulator Horner).
	static inline void ct_round_bs(uint64_t s[8])
	{
		ct_whirlpool_sbox_bitsliced(s);

		for (int k = 0; k < 8; ++k)
			s[k] = rotl_bytes_01234567(s[k]);

		uint64_t acc[8];
		for (int k = 0; k < 8; ++k)
			acc[k] = rotate_left(s[k], 32) ^ rotate_left(s[k], 56);
		ct_xtime_bs<0x1d>(acc);

		for (int k = 0; k < 8; ++k)
			acc[k] ^= rotate_left(s[k], 16) ^ rotate_left(s[k], 40);
		ct_xtime_bs<0x1d>(acc);

		for (int k = 0; k < 8; ++k)
			acc[k] ^= rotate_left(s[k], 48);
		ct_xtime_bs<0x1d>(acc);

		for (int k = 0; k < 8; ++k)
		{
			const uint64_t v = s[k];
			const uint64_t p = rotate_left(v, 8) ^ rotate_left(v, 24);
			s[k] = acc[k] ^ v ^ p ^ rotate_left(p, 32);
		}
	}
#else
	template<int a>
	static inline uint64_t G(const uint64_t* ll)
	{
			return whirlpool_constants<void>::T[0][static_cast<unsigned char>(ll[a % 8])]
				^ whirlpool_constants<void>::T[1][static_cast<unsigned char>(ll[(a - 1) % 8] >> 8)]
				^ whirlpool_constants<void>::T[2][static_cast<unsigned char>(ll[(a - 2) % 8] >> 16)]
				^ whirlpool_constants<void>::T[3][static_cast<unsigned char>(ll[(a - 3) % 8] >> 24)]
				^ whirlpool_constants<void>::T[4][static_cast<unsigned char>(ll[(a - 4) % 8] >> 32)]
				^ whirlpool_constants<void>::T[5][static_cast<unsigned char>(ll[(a - 5) % 8] >> 40)]
				^ whirlpool_constants<void>::T[6][static_cast<unsigned char>(ll[(a - 6) % 8] >> 48)]
				^ whirlpool_constants<void>::T[7][static_cast<unsigned char>(ll[(a - 7) % 8] >> 56)];
	}
#endif
}

class whirlpool_provider
{
public:
	static const bool is_xof = false;

	whirlpool_provider()
	{
	}

	~whirlpool_provider()
	{
		clear();
	}

	inline void init()
	{
		pos = 0;
		total = 0;
		memset(&h[0], 0, sizeof(uint64_t)*8);
	}

	inline void update(const unsigned char* data, size_t len)
	{
		detail::absorb_bytes(data, len, 64, 64, m.data(), pos, total,
			[this](const unsigned char* data, size_t len) { transform(data, len); });
	}

	inline void final(unsigned char* hash)
	{
		total += pos * 8;
		m[pos++] = 0x80;
		if (pos > 32)
		{
			if (pos != 64)
				memset(&m[pos], 0, 64 - pos);
			transform(m.data(), 1);
			pos = 0;
		}
		memset(&m[pos], 0, 56 - pos);
		store_be<uint64_t>(&m[64 - 8], total);
		transform(m.data(), 1);
		store_le_bytes(hash, h.data(), 0, hash_size() / 8);
	}

	inline void clear()
	{
		zero_memory(h);
		zero_memory(m);
	}

	inline size_t hash_size() const { return 512; }

private:
	inline void transform(const unsigned char* mp, size_t num_blks)
	{
		for (uint64_t b = 0; b < num_blks; b++)
		{
			uint64_t K[8], state[8], M[8];

			memcpy(K, h.data(), sizeof(K));
			load_le_block(M, mp, 8);
			for (int i = 0; i < 8; ++i)
				state[i] = h[i] ^ M[i];

#if DIGESTPP_CONSTANT_TIME
			to_bitplanes_64(K);
			to_bitplanes_64(state);

			for (int r = 0; r < 10; ++r)
			{
				whirlpool_functions::ct_round_bs(K);
				for (int k = 0; k < 8; ++k)
					K[k] ^= whirlpool_constants<void>::RC_BS[r][k];

				whirlpool_functions::ct_round_bs(state);
				for (int k = 0; k < 8; ++k)
					state[k] ^= K[k];
			}

			from_bitplanes_64(state);
#else
			for (int r = 0; r < 10; ++r)
			{
				uint64_t L[8];

				L[0] = whirlpool_functions::G<0 + 8>(K) ^ whirlpool_constants<void>::RC[r];
				L[1] = whirlpool_functions::G<1 + 8>(K);
				L[2] = whirlpool_functions::G<2 + 8>(K);
				L[3] = whirlpool_functions::G<3 + 8>(K);
				L[4] = whirlpool_functions::G<4 + 8>(K);
				L[5] = whirlpool_functions::G<5 + 8>(K);
				L[6] = whirlpool_functions::G<6 + 8>(K);
				L[7] = whirlpool_functions::G<7 + 8>(K);

				memcpy(K, L, sizeof(L));

				L[0] ^= whirlpool_functions::G<0 + 8>(state);
				L[1] ^= whirlpool_functions::G<1 + 8>(state);
				L[2] ^= whirlpool_functions::G<2 + 8>(state);
				L[3] ^= whirlpool_functions::G<3 + 8>(state);
				L[4] ^= whirlpool_functions::G<4 + 8>(state);
				L[5] ^= whirlpool_functions::G<5 + 8>(state);
				L[6] ^= whirlpool_functions::G<6 + 8>(state);
				L[7] ^= whirlpool_functions::G<7 + 8>(state);

				memcpy(state, L, sizeof(L));
			}
#endif

			for (int i = 0; i < 8; ++i)
				h[i] ^= state[i] ^ M[i];
			mp += 64;
		}
	}

	std::array<uint64_t, 8> h;
	std::array<unsigned char, 64> m;
	size_t pos;
	uint64_t total;

};

} // namespace detail

} // namespace digestpp

#endif