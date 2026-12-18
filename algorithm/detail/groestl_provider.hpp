/*
This code is written by kerukuro and released into public domain.
*/

#ifndef DIGESTPP_PROVIDERS_GROESTL_HPP
#define DIGESTPP_PROVIDERS_GROESTL_HPP

#include "../../detail/functions.hpp"
#include "../../detail/absorb_data.hpp"
#include "../../detail/validate_hash_size.hpp"
#if DIGESTPP_CONSTANT_TIME
#include "../../detail/ct_primitives.hpp"
#else
#include "constants/groestl_constants.hpp"
#endif
#include <array>
#include <type_traits>

namespace digestpp
{

namespace detail
{

namespace groestl_functions
{
#if DIGESTPP_CONSTANT_TIME
	// Parallel 8-bit rotate-right of byte b by [0,1,2,3,4,5,6,7] for bitsliced P8 ShiftBytes.
	static DIGESTPP_ALWAYS_INLINE uint64_t rotr_bytes_P8(uint64_t x)
	{
		x = (x & 0x00ff00ff00ff00ffull)
			| ((x >> 1) & 0x7f007f007f007f00ull)
			| ((x << 7) & 0x8000800080008000ull);
		x = (x & 0x0000ffff0000ffffull)
			| ((x >> 2) & 0x3f3f00003f3f0000ull)
			| ((x << 6) & 0xc0c00000c0c00000ull);
		x = (x & 0x00000000ffffffffull)
			| ((x >> 4) & 0x0f0f0f0f00000000ull)
			| ((x << 4) & 0xf0f0f0f000000000ull);
		return x;
	}

	// Parallel 8-bit rotate-right of byte b by [1,3,5,7,0,2,4,6] for bitsliced Q8 ShiftBytes.
	static DIGESTPP_ALWAYS_INLINE uint64_t rotr_bytes_Q8(uint64_t x)
	{
		x = (x & 0xffffffff00000000ull)
			| ((x >> 1) & 0x000000007f7f7f7full)
			| ((x << 7) & 0x0000000080808080ull);
		x = (x & 0x00ff00ff00ff00ffull)
			| ((x >> 2) & 0x3f003f003f003f00ull)
			| ((x << 6) & 0xc000c000c000c000ull);
		x = (x & 0x0000ffff0000ffffull)
			| ((x >> 4) & 0x0f0f00000f0f0000ull)
			| ((x << 4) & 0xf0f00000f0f00000ull);
		return x;
	}

	// Parallel 16-bit lane rotate-right stage by S (1, 2, or 4) on bytes selected by mask M.
	template<unsigned S, uint64_t M>
	static DIGESTPP_ALWAYS_INLINE void rotr16_pair_stage(uint64_t& lo, uint64_t& hi)
	{
		const uint64_t keep = ~M;
		const uint64_t lo_mask = M & (0x0101010101010101ull * ((1u << (8u - S)) - 1u));
		const uint64_t hi_mask = M ^ lo_mask;
		const uint64_t nlo = (lo & keep) | ((lo >> S) & lo_mask) | ((hi << (8u - S)) & hi_mask);
		const uint64_t nhi = (hi & keep) | ((hi >> S) & lo_mask) | ((lo << (8u - S)) & hi_mask);
		lo = nlo;
		hi = nhi;
	}

	// Parallel 16-bit lane rotate-right by [0,1,2,3,4,5,6,11] for bitsliced P16 ShiftBytes.
	static DIGESTPP_ALWAYS_INLINE void rotr_bytes_P16(uint64_t& lo, uint64_t& hi)
	{
		rotr16_pair_stage<1, 0xff00ff00ff00ff00ull>(lo, hi);
		rotr16_pair_stage<2, 0xffff0000ffff0000ull>(lo, hi);
		rotr16_pair_stage<4, 0x00ffffff00000000ull>(lo, hi);
		const uint64_t t = (lo ^ hi) & 0xff00000000000000ull;
		lo ^= t;
		hi ^= t;
	}

	// Parallel 16-bit lane rotate-right by [1,3,5,11,0,2,4,6] for bitsliced Q16 ShiftBytes.
	static DIGESTPP_ALWAYS_INLINE void rotr_bytes_Q16(uint64_t& lo, uint64_t& hi)
	{
		rotr16_pair_stage<1, 0x00000000ffffffffull>(lo, hi);
		rotr16_pair_stage<2, 0xff00ff00ff00ff00ull>(lo, hi);
		rotr16_pair_stage<4, 0xffff000000ff0000ull>(lo, hi);
		const uint64_t t = (lo ^ hi) & 0x00000000ff000000ull;
		lo ^= t;
		hi ^= t;
	}

	// Bitsliced Groestl MixBytes on 8 bitplanes (single-accumulator Horner evaluation).
	static inline void ct_groestl_mix_bytes_bs(uint64_t s[8])
	{
		uint64_t acc[8];
		for (int k = 0; k < 8; ++k)
		{
			const uint64_t t0 = s[k] ^ rotate_right(s[k], 8);
			acc[k] = rotate_right(t0, 24) ^ rotate_right(t0, 48);
		}
		ct_xtime_bs<0x1b>(acc);

		for (int k = 0; k < 8; ++k)
		{
			const uint64_t v = s[k];
			acc[k] ^= v ^ rotate_right(v, 8) ^ rotate_right(v, 16)
				^ rotate_right(v, 40) ^ rotate_right(v, 56);
		}
		ct_xtime_bs<0x1b>(acc);

		for (int k = 0; k < 8; ++k)
		{
			const uint64_t v = s[k];
			const uint64_t t0 = v ^ rotate_right(v, 8);
			s[k] = acc[k] ^ rotate_right(v, 16) ^ rotate_right(t0, 32) ^ rotate_right(t0, 48);
		}
	}

	static inline void gr8_round_P_bs(uint64_t s[8], uint64_t r)
	{
		s[0] ^= (0ull - ((r >> 0) & 1ull)) & 0xffull;
		s[1] ^= (0ull - ((r >> 1) & 1ull)) & 0xffull;
		s[2] ^= (0ull - ((r >> 2) & 1ull)) & 0xffull;
		s[3] ^= (0ull - ((r >> 3) & 1ull)) & 0xffull;
		s[4] ^= 0xaaull;
		s[5] ^= 0xccull;
		s[6] ^= 0xf0ull;

		ct_aes_sbox_bitsliced(s);

		for (int k = 0; k < 8; ++k)
			s[k] = rotr_bytes_P8(s[k]);

		ct_groestl_mix_bytes_bs(s);
	}

	static inline void gr8_round_Q_bs(uint64_t s[8], uint64_t r)
	{
		s[0] ^= 0xffffffffffffffffull ^ (((0ull - ((r >> 0) & 1ull)) & 0xffull) << 56);
		s[1] ^= 0xffffffffffffffffull ^ (((0ull - ((r >> 1) & 1ull)) & 0xffull) << 56);
		s[2] ^= 0xffffffffffffffffull ^ (((0ull - ((r >> 2) & 1ull)) & 0xffull) << 56);
		s[3] ^= 0xffffffffffffffffull ^ (((0ull - ((r >> 3) & 1ull)) & 0xffull) << 56);
		s[4] ^= 0x55ffffffffffffffull;
		s[5] ^= 0x33ffffffffffffffull;
		s[6] ^= 0x0fffffffffffffffull;
		s[7] ^= 0xffffffffffffffffull;

		ct_aes_sbox_bitsliced(s);

		for (int k = 0; k < 8; ++k)
			s[k] = rotr_bytes_Q8(s[k]);

		ct_groestl_mix_bytes_bs(s);
	}

	static inline void gr16_round_P_bs(uint64_t lo[8], uint64_t hi[8], uint64_t r)
	{
		const uint64_t m0 = (0ull - ((r >> 0) & 1ull)) & 0xffull;
		const uint64_t m1 = (0ull - ((r >> 1) & 1ull)) & 0xffull;
		const uint64_t m2 = (0ull - ((r >> 2) & 1ull)) & 0xffull;
		const uint64_t m3 = (0ull - ((r >> 3) & 1ull)) & 0xffull;
		lo[0] ^= m0; hi[0] ^= m0;
		lo[1] ^= m1; hi[1] ^= m1;
		lo[2] ^= m2; hi[2] ^= m2;
		lo[3] ^= m3; hi[3] ^= m3;
		lo[4] ^= 0xaaull; hi[4] ^= 0xaaull;
		lo[5] ^= 0xccull; hi[5] ^= 0xccull;
		lo[6] ^= 0xf0ull; hi[6] ^= 0xf0ull;
		hi[7] ^= 0xffull;

		ct_aes_sbox_bitsliced(lo);
		ct_aes_sbox_bitsliced(hi);

		for (int k = 0; k < 8; ++k)
			rotr_bytes_P16(lo[k], hi[k]);

		ct_groestl_mix_bytes_bs(lo);
		ct_groestl_mix_bytes_bs(hi);
	}

	static inline void gr16_round_Q_bs(uint64_t lo[8], uint64_t hi[8], uint64_t r)
	{
		const uint64_t m0 = 0xffffffffffffffffull ^ (((0ull - ((r >> 0) & 1ull)) & 0xffull) << 56);
		const uint64_t m1 = 0xffffffffffffffffull ^ (((0ull - ((r >> 1) & 1ull)) & 0xffull) << 56);
		const uint64_t m2 = 0xffffffffffffffffull ^ (((0ull - ((r >> 2) & 1ull)) & 0xffull) << 56);
		const uint64_t m3 = 0xffffffffffffffffull ^ (((0ull - ((r >> 3) & 1ull)) & 0xffull) << 56);
		lo[0] ^= m0; hi[0] ^= m0;
		lo[1] ^= m1; hi[1] ^= m1;
		lo[2] ^= m2; hi[2] ^= m2;
		lo[3] ^= m3; hi[3] ^= m3;
		lo[4] ^= 0x55ffffffffffffffull; hi[4] ^= 0x55ffffffffffffffull;
		lo[5] ^= 0x33ffffffffffffffull; hi[5] ^= 0x33ffffffffffffffull;
		lo[6] ^= 0x0fffffffffffffffull; hi[6] ^= 0x0fffffffffffffffull;
		lo[7] ^= 0xffffffffffffffffull; hi[7] ^= 0x00ffffffffffffffull;

		ct_aes_sbox_bitsliced(lo);
		ct_aes_sbox_bitsliced(hi);

		for (int k = 0; k < 8; ++k)
			rotr_bytes_Q16(lo[k], hi[k]);

		ct_groestl_mix_bytes_bs(lo);
		ct_groestl_mix_bytes_bs(hi);
	}

	template<int R>
	struct ct_groestl_impl;

	template<>
	struct ct_groestl_impl<8>
	{
		static inline void transform(uint64_t* h, const unsigned char* mp)
		{
			uint64_t AP[8], AQ[8];
			for (int column = 0; column < 8; column++)
			{
				uint64_t mc = load_le<uint64_t>(mp + column * sizeof(uint64_t));
				AP[column] = h[column] ^ mc;
				AQ[column] = mc;
			}

			to_bitplanes_64(AP);
			for (uint64_t r = 0; r < 10; ++r)
				gr8_round_P_bs(AP, r);

			to_bitplanes_64(AQ);
			for (uint64_t r = 0; r < 10; ++r)
				gr8_round_Q_bs(AQ, r);

			for (int k = 0; k < 8; ++k)
				AP[k] ^= AQ[k];
			from_bitplanes_64(AP);

			for (int column = 0; column < 8; column++)
				h[column] ^= AP[column];
		}

		static inline void outputTransform(uint64_t* h)
		{
			uint64_t t[8];
			memcpy(t, h, sizeof(t));
			to_bitplanes_64(t);
			for (uint64_t r = 0; r < 10; ++r)
				gr8_round_P_bs(t, r);
			from_bitplanes_64(t);
			for (int column = 0; column < 8; column++)
				h[column] ^= t[column];
		}
	};

	template<>
	struct ct_groestl_impl<16>
	{
		static inline void transform(uint64_t* h, const unsigned char* mp)
		{
			uint64_t AP[16], AQ[16];
			for (int column = 0; column < 16; column++)
			{
				uint64_t mc = load_le<uint64_t>(mp + column * sizeof(uint64_t));
				AP[column] = h[column] ^ mc;
				AQ[column] = mc;
			}

			to_bitplanes_64(AP);
			to_bitplanes_64(AP + 8);
			for (uint64_t r = 0; r < 14; ++r)
				gr16_round_P_bs(AP, AP + 8, r);

			to_bitplanes_64(AQ);
			to_bitplanes_64(AQ + 8);
			for (uint64_t r = 0; r < 14; ++r)
				gr16_round_Q_bs(AQ, AQ + 8, r);

			for (int k = 0; k < 16; ++k)
				AP[k] ^= AQ[k];
			from_bitplanes_64(AP);
			from_bitplanes_64(AP + 8);

			for (int column = 0; column < 16; column++)
				h[column] ^= AP[column];
		}

		static inline void outputTransform(uint64_t* h)
		{
			uint64_t t[16];
			memcpy(t, h, sizeof(t));
			to_bitplanes_64(t);
			to_bitplanes_64(t + 8);
			for (uint64_t r = 0; r < 14; ++r)
				gr16_round_P_bs(t, t + 8, r);
			from_bitplanes_64(t);
			from_bitplanes_64(t + 8);
			for (int column = 0; column < 16; column++)
				h[column] ^= t[column];
		}
	};

	template<int R>
	static inline void transform(uint64_t* h, const unsigned char* mp)
	{
		ct_groestl_impl<R>::transform(h, mp);
	}

	template<int R>
	static inline void outputTransform(uint64_t* h)
	{
		ct_groestl_impl<R>::outputTransform(h);
	}
#else
	template<int R>
	static inline void roundP(uint64_t* x, uint64_t* y, uint64_t i)
	{
	   for (int idx = 0; idx < R; idx++)
		   x[idx] ^= (static_cast<uint64_t>(idx) << 4) ^ i;

	   for (int c = R - 1; c >= 0; c--)
		   y[c] = groestl_constants<void>::T[0][static_cast<unsigned char>(x[(c + 0) % R])]
			   ^ groestl_constants<void>::T[1][static_cast<unsigned char>(x[(c + 1) % R] >> 8)]
			   ^ groestl_constants<void>::T[2][static_cast<unsigned char>(x[(c + 2) % R] >> 16)]
			   ^ groestl_constants<void>::T[3][static_cast<unsigned char>(x[(c + 3) % R] >> 24)]
			   ^ groestl_constants<void>::T[4][static_cast<unsigned char>(x[(c + 4) % R] >> 32)]
			   ^ groestl_constants<void>::T[5][static_cast<unsigned char>(x[(c + 5) % R] >> 40)]
			   ^ groestl_constants<void>::T[6][static_cast<unsigned char>(x[(c + 6) % R] >> 48)]
			   ^ groestl_constants<void>::T[7][static_cast<unsigned char>(x[(c + (R == 16 ? 11 : 7)) % R] >> 56)];
	}

	template<int R>
	static inline void roundQ(uint64_t* x, uint64_t* y, uint64_t i)
	{
	   for (int idx = 0; idx < R; idx++)
		   x[idx] ^= (0xffffffffffffffffull - (static_cast<uint64_t>(idx) << 60)) ^ i;

	   for (int c = R - 1; c >= 0; c--)
		   y[c] = groestl_constants<void>::T[0][static_cast<unsigned char>(x[(c + 1) % R])]
			   ^ groestl_constants<void>::T[1][static_cast<unsigned char>(x[(c + 3) % R] >> 8)]
			   ^ groestl_constants<void>::T[2][static_cast<unsigned char>(x[(c + 5) % R] >> 16)]
			   ^ groestl_constants<void>::T[3][static_cast<unsigned char>(x[(c + (R == 16 ? 11 : 7)) % R] >> 24)]
			   ^ groestl_constants<void>::T[4][static_cast<unsigned char>(x[(c + 0) % R] >> 32)]
			   ^ groestl_constants<void>::T[5][static_cast<unsigned char>(x[(c + 2) % R] >> 40)]
			   ^ groestl_constants<void>::T[6][static_cast<unsigned char>(x[(c + 4) % R] >> 48)]
			   ^ groestl_constants<void>::T[7][static_cast<unsigned char>(x[(c + 6) % R] >> 56)];
	}

	template<int R>
	static inline void transform(uint64_t* h, const unsigned char* mp)
	{
		uint64_t AQ1[R], AQ2[R], AP1[R], AP2[R];

		for (int column = 0; column < R; column++)
		{
			uint64_t mc = load_le<uint64_t>(mp + column * sizeof(uint64_t));
			AP1[column] = h[column] ^ mc;
			AQ1[column] = mc;
		}

		for (uint64_t r = 0; r < (R == 16 ? 14 : 10); r += 2)
		{
			roundP<R>(AP1, AP2, r);
			roundP<R>(AP2, AP1, r + 1);
			roundQ<R>(AQ1, AQ2, r << 56);
			roundQ<R>(AQ2, AQ1, (r + 1ull) << 56);
		}

		for (int column = 0; column < R; column++)
		{
			h[column] = AP1[column] ^ AQ1[column] ^ h[column];
		}
	}

	template<int R>
	static inline void outputTransform(uint64_t* h)
	{
		uint64_t t1[R];
		uint64_t t2[R];

		for (int column = 0; column < R; column++) {
			t1[column] = h[column];
		}

		for (uint64_t r = 0; r < (R == 16 ? 14 : 10); r += 2) {
			roundP<R>(t1, t2, r);
			roundP<R>(t2, t1, r+1);
		}

		for (int column = 0; column < R; column++) {
			h[column] ^= t1[column];
		}
	}
#endif

}

template<size_t HS = 0>
class groestl_provider
{
public:
	static const bool is_xof = false;

	template<size_t hss=HS, typename std::enable_if<hss == 0>::type* = nullptr>
	groestl_provider(size_t hashsize)
		: hs(hashsize)
	{
		validate_hash_size(hashsize, 512);
	}

	template<size_t hss=HS, typename std::enable_if<hss != 0>::type* = nullptr>
	groestl_provider()
		: hs(hss)
	{
		static_assert(hss <= 512 && hss > 0 && hss % 8 == 0, "invalid hash size");
	}

	~groestl_provider()
	{
		clear();
	}

	inline void init()
	{
		pos = 0;
		total = 0;
		memset(&h[0], 0, sizeof(uint64_t)*16);
		uint64_t hss = static_cast<uint64_t>(hash_size());
		h[hss > 256 ? 15 : 7] = byteswap(hss);
	}

	inline void update(const unsigned char* data, size_t len)
	{
		detail::absorb_bytes(data, len, block_bytes(), block_bytes(), m.data(), pos, total,
			[this](const unsigned char* data, size_t len) { transform(data, len); });
	}

	inline void final(unsigned char* hash)
	{
		m[pos++] = 0x80;
		total += pos * 8;
		size_t limit = block_bytes();
		if (pos > limit - 8)
		{
			if (limit != pos)
				memset(&m[pos], 0, limit - pos);
			transform(m.data(), 1);
			total += (block_bytes() - pos) * 8;
			pos = 0;
		}
		memset(&m[pos], 0, limit - 8 - pos);
		total += (block_bytes() - pos) * 8;
		store_be<uint64_t>(&m[limit - 8], total / 8 / block_bytes());
		transform(m.data(), 1);
		outputTransform();

		store_le_bytes(hash, h.data(), limit - hash_size() / 8, hash_size() / 8);
	}

	inline void clear()
	{
		zero_memory(h);
		zero_memory(m);
	}

	inline size_t hash_size() const { return hs; }

private:
	inline size_t block_bytes() const { return hs > 256 ? 128 : 64; }

	inline void outputTransform()
	{
		if (hs > 256)
			groestl_functions::outputTransform<16>(&h[0]);
		else
			groestl_functions::outputTransform<8>(&h[0]);
	}

	inline void transform(const unsigned char* mp, size_t num_blks)
	{
		for (size_t blk = 0; blk < num_blks; blk++)
		{
			if (hs > 256)
				groestl_functions::transform<16>(&h[0], mp + block_bytes() * blk);
			else
				groestl_functions::transform<8>(&h[0], mp + block_bytes() * blk);
		}
	}

	std::array<uint64_t, 16> h;
	std::array<unsigned char, 128> m;
	size_t hs;
	size_t pos;
	uint64_t total;

};

} // namespace detail

} // namespace digestpp

#endif
