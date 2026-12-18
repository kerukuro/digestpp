/*
This code is written by kerukuro and released into public domain.
*/

#ifndef DIGESTPP_PROVIDERS_ECHO_HPP
#define DIGESTPP_PROVIDERS_ECHO_HPP

#include <stdexcept>

#include "../../detail/functions.hpp"
#include "../../detail/absorb_data.hpp"
#include "../../detail/validate_hash_size.hpp"
#if DIGESTPP_CONSTANT_TIME
#include "../../detail/ct_primitives.hpp"
#else
#include "constants/echo_constants.hpp"
#endif
#include <array>
#include <algorithm>
#include <type_traits>

namespace digestpp
{

namespace detail
{

namespace echo_functions
{
#if DIGESTPP_CONSTANT_TIME
	// Bitsliced AES ShiftRows across all 4 AES states in one ECHO big column.
	static DIGESTPP_ALWAYS_INLINE uint64_t echo_shift_rows_bs(uint64_t x)
	{
		return (x & 0x000000ff000000ffull)
			 | ((x >> 32) & 0x000000000000ff00ull)
			 | ((x << 31) & 0x0000550000000000ull)
			 | ((x << 33) & 0x0000aa0000000000ull)
			 | ((x >>  1) & 0x0055000000550000ull)
			 | ((x <<  1) & 0x00aa000000aa0000ull)
			 | ((x >> 33) & 0x0000000055000000ull)
			 | ((x >> 31) & 0x00000000aa000000ull)
			 | ((x << 32) & 0xff00000000000000ull);
	}

	static DIGESTPP_ALWAYS_INLINE uint64_t rot32_r8(uint64_t x)
	{
		return ((x >> 8) & 0x00ffffff00ffffffull) | ((x << 24) & 0xff000000ff000000ull);
	}

	static DIGESTPP_ALWAYS_INLINE uint64_t rot32_r16(uint64_t x)
	{
		return ((x >> 16) & 0x0000ffff0000ffffull) | ((x << 16) & 0xffff0000ffff0000ull);
	}

	// One full bitsliced AES round (SubBytes -> ShiftRows -> MixColumns) on 4 states (64 bytes).
	static inline void echo_aes_round_bs(uint64_t s[8])
	{
		ct_aes_sbox_bitsliced(s);

		uint64_t u[8];
		for (int k = 0; k < 8; ++k)
		{
			const uint64_t v = echo_shift_rows_bs(s[k]);
			const uint64_t r8 = rot32_r8(v);
			u[k] = v ^ r8;
			s[k] = r8 ^ rot32_r16(u[k]);
		}
		ct_xtime_bs<0x1b>(u);
		for (int k = 0; k < 8; ++k)
			s[k] ^= u[k];
	}

	// XOR counter+0..counter+3 into words {0,2,4,6} directly in bitplanes (counter is always a multiple of 4).
	static DIGESTPP_ALWAYS_INLINE void echo_add_counter_bs(uint64_t s[8], uint64_t counter)
	{
		s[0] ^= (((counter >> 0) & 0x0101010101010101ull) * 0x55ull) ^ 0x44ull;
		s[1] ^= (((counter >> 1) & 0x0101010101010101ull) * 0x55ull) ^ 0x50ull;
		s[2] ^= ((counter >> 2) & 0x0101010101010101ull) * 0x55ull;
		s[3] ^= ((counter >> 3) & 0x0101010101010101ull) * 0x55ull;
		s[4] ^= ((counter >> 4) & 0x0101010101010101ull) * 0x55ull;
		s[5] ^= ((counter >> 5) & 0x0101010101010101ull) * 0x55ull;
		s[6] ^= ((counter >> 6) & 0x0101010101010101ull) * 0x55ull;
		s[7] ^= ((counter >> 7) & 0x0101010101010101ull) * 0x55ull;
	}

	// Bitsliced BigShiftRows across the 4 big columns (zero shifts).
	static inline void echo_big_shift_rows_bs(uint64_t C[4][8])
	{
		for (int k = 0; k < 8; ++k)
		{
			const uint64_t a0 = C[0][k];
			const uint64_t a1 = C[1][k];
			const uint64_t a2 = C[2][k];
			const uint64_t a3 = C[3][k];
			C[0][k] = (a0 & 0x0303030303030303ull) | (a1 & 0x0c0c0c0c0c0c0c0cull)
					| (a2 & 0x3030303030303030ull) | (a3 & 0xc0c0c0c0c0c0c0c0ull);
			C[1][k] = (a1 & 0x0303030303030303ull) | (a2 & 0x0c0c0c0c0c0c0c0cull)
					| (a3 & 0x3030303030303030ull) | (a0 & 0xc0c0c0c0c0c0c0c0ull);
			C[2][k] = (a2 & 0x0303030303030303ull) | (a3 & 0x0c0c0c0c0c0c0c0cull)
					| (a0 & 0x3030303030303030ull) | (a1 & 0xc0c0c0c0c0c0c0c0ull);
			C[3][k] = (a3 & 0x0303030303030303ull) | (a0 & 0x0c0c0c0c0c0c0c0cull)
					| (a1 & 0x3030303030303030ull) | (a2 & 0xc0c0c0c0c0c0c0c0ull);
		}
	}

	static DIGESTPP_ALWAYS_INLINE uint64_t rot8_r2(uint64_t x)
	{
		return ((x >> 2) & 0x3f3f3f3f3f3f3f3full) | ((x << 6) & 0xc0c0c0c0c0c0c0c0ull);
	}

	static DIGESTPP_ALWAYS_INLINE uint64_t rot8_r4(uint64_t x)
	{
		return ((x >> 4) & 0x0f0f0f0f0f0f0f0full) | ((x << 4) & 0xf0f0f0f0f0f0f0f0ull);
	}

	// Bitsliced BigMixColumns on one big column (16 parallel GF(2^8) 4-byte columns).
	static inline void echo_big_mix_col_bs(uint64_t s[8])
	{
		uint64_t u[8];
		for (int k = 0; k < 8; ++k)
		{
			const uint64_t v = s[k];
			const uint64_t r2 = rot8_r2(v);
			u[k] = v ^ r2;
			s[k] = r2 ^ rot8_r4(u[k]);
		}
		ct_xtime_bs<0x1b>(u);
		for (int k = 0; k < 8; ++k)
			s[k] ^= u[k];
	}

	// Run all ECHO outer rounds entirely in bitplanes (transpose once in, once out).
	static inline void ct_transform_rounds(uint64_t w[32], const uint64_t salt[2], uint64_t counter, int rounds)
	{
		uint64_t salt_bs[8] = {
			salt[0], salt[1], salt[0], salt[1],
			salt[0], salt[1], salt[0], salt[1]
		};
		to_bitplanes_64(salt_bs);

		uint64_t C[4][8];
		for (int g = 0; g < 4; ++g)
		{
			memcpy(C[g], w + g * 8, sizeof(C[g]));
			to_bitplanes_64(C[g]);
		}

		for (int l = 0; l < rounds; ++l)
		{
			for (int g = 0; g < 4; ++g)
			{
				echo_aes_round_bs(C[g]);
				echo_add_counter_bs(C[g], counter);
				counter += 4;
				echo_aes_round_bs(C[g]);
				for (int k = 0; k < 8; ++k)
					C[g][k] ^= salt_bs[k];
			}
			echo_big_shift_rows_bs(C);
			for (int g = 0; g < 4; ++g)
				echo_big_mix_col_bs(C[g]);
		}

		for (int g = 0; g < 4; ++g)
		{
			from_bitplanes_64(C[g]);
			memcpy(w + g * 8, C[g], sizeof(C[g]));
		}
	}
#else
	static inline void shift_rows(uint64_t* w)
	{
		std::swap(w[2], w[10]);
		std::swap(w[3], w[11]);
		std::swap(w[4], w[20]);
		std::swap(w[5], w[21]);
		std::swap(w[6], w[30]);
		std::swap(w[7], w[31]);
		std::swap(w[12], w[28]);
		std::swap(w[13], w[29]);
		std::swap(w[22], w[14]);
		std::swap(w[23], w[15]);
		std::swap(w[30], w[14]);
		std::swap(w[31], w[15]);
		std::swap(w[26], w[18]);
		std::swap(w[27], w[19]);
		std::swap(w[26], w[10]);
		std::swap(w[27], w[11]);
	}

	static inline void mix_columns(uint64_t* w)
	{
		for (int i = 0; i < 4; i++)
		{
			for (int j = 0; j < 2; j++)
			{
				const uint64_t firstbits = 0xfefefefefefefefeull;
				const uint64_t lastbit = 0x0101010101010101ull;
				size_t idx = i * 4 * 2 + j;
				uint64_t a = w[idx];
				uint64_t b = w[idx + 2];
				uint64_t c = w[idx + 4];
				uint64_t d = w[idx + 6];

				uint64_t dblA = ((a << 1) & firstbits) ^ (((a >> 7) & lastbit) * 0x1b);
				uint64_t dblB = ((b << 1) & firstbits) ^ (((b >> 7) & lastbit) * 0x1b);
				uint64_t dblC = ((c << 1) & firstbits) ^ (((c >> 7) & lastbit) * 0x1b);
				uint64_t dblD = ((d << 1) & firstbits) ^ (((d >> 7) & lastbit) * 0x1b);

				w[idx] = dblA ^ dblB ^ b ^ c ^ d;
				w[idx + 2] = dblB ^ dblC ^ c ^ d ^ a;
				w[idx + 4] = dblC ^ dblD ^ d ^ a ^ b;
				w[idx + 6] = dblD ^ dblA ^ a ^ b ^ c;
			}
		}
	}

	static inline void sub_words(uint64_t* w, uint64_t* salt, uint64_t& counter)
	{
		for (int r = 0; r < 16; r++)
		{
			size_t idx = r * 2;
			size_t idx1 = r * 2 + 1;
			uint32_t t0 = static_cast<uint32_t>(counter)
				^ echo_constants<void>::T[0][(unsigned char)(w[idx])]
				^ echo_constants<void>::T[1][(unsigned char)(w[idx] >> 40)]
				^ echo_constants<void>::T[2][(unsigned char)(w[idx1] >> 16)]
				^ echo_constants<void>::T[3][(unsigned char)(w[idx1] >> 56)];
			uint32_t t1 = (counter >> 32)
				^ echo_constants<void>::T[0][(unsigned char)(w[idx] >> 32)]
				^ echo_constants<void>::T[1][(unsigned char)(w[idx1] >> 8)]
				^ echo_constants<void>::T[2][(unsigned char)(w[idx1] >> 48)]
				^ echo_constants<void>::T[3][(unsigned char)(w[idx] >> 24)];
			uint32_t t2 = echo_constants<void>::T[0][(unsigned char)(w[idx1])]
				^ echo_constants<void>::T[1][(unsigned char)(w[idx1] >> 40)]
				^ echo_constants<void>::T[2][(unsigned char)(w[idx] >> 16)]
				^ echo_constants<void>::T[3][(unsigned char)(w[idx] >> 56)];
			uint32_t t3 = echo_constants<void>::T[0][(unsigned char)(w[idx1] >> 32)]
				^ echo_constants<void>::T[1][(unsigned char)(w[idx] >> 8)]
				^ echo_constants<void>::T[2][(unsigned char)(w[idx] >> 48)]
				^ echo_constants<void>::T[3][(unsigned char)(w[idx1] >> 24)];

			++counter;

			w[idx] = static_cast<uint64_t>(echo_constants<void>::T[0][(unsigned char)(t0)]
				^ echo_constants<void>::T[1][(unsigned char)(t1 >> 8)]
				^ echo_constants<void>::T[2][(unsigned char)(t2 >> 16)]
				^ echo_constants<void>::T[3][(unsigned char)(t3 >> 24)])
				^ (
					static_cast<uint64_t>(echo_constants<void>::T[0][(unsigned char)(t1)]
						^ echo_constants<void>::T[1][(unsigned char)(t2 >> 8)]
						^ echo_constants<void>::T[2][(unsigned char)(t3 >> 16)]
						^ echo_constants<void>::T[3][(unsigned char)(t0 >> 24)])
					<< 32)
				^ salt[0];
			w[idx + 1] = static_cast<uint64_t>(echo_constants<void>::T[0][(unsigned char)(t2)]
				^ echo_constants<void>::T[1][(unsigned char)(t3 >> 8)]
				^ echo_constants<void>::T[2][(unsigned char)(t0 >> 16)]
				^ echo_constants<void>::T[3][(unsigned char)(t1 >> 24)])
				^ (
					static_cast<uint64_t>(echo_constants<void>::T[0][(unsigned char)(t3)]
						^ echo_constants<void>::T[1][(unsigned char)(t0 >> 8)]
						^ echo_constants<void>::T[2][(unsigned char)(t1 >> 16)]
						^ echo_constants<void>::T[3][(unsigned char)(t2 >> 24)])
					<< 32)
				^ salt[1];
		}
	}
#endif


	static inline void final256(uint64_t* h, uint64_t* w)
	{
		h[0] = h[0] ^ h[8] ^ h[16] ^ h[24] ^ w[0] ^ w[8] ^ w[16] ^ w[24];
		h[1] = h[1] ^ h[9] ^ h[17] ^ h[25] ^ w[1] ^ w[9] ^ w[17] ^ w[25];
		h[2] = h[2] ^ h[10] ^ h[18] ^ h[26] ^ w[2] ^ w[10] ^ w[18] ^ w[26];
		h[3] = h[3] ^ h[11] ^ h[19] ^ h[27] ^ w[3] ^ w[11] ^ w[19] ^ w[27];
		h[4] = h[4] ^ h[12] ^ h[20] ^ h[28] ^ w[4] ^ w[12] ^ w[20] ^ w[28];
		h[5] = h[5] ^ h[13] ^ h[21] ^ h[29] ^ w[5] ^ w[13] ^ w[21] ^ w[29];
		h[6] = h[6] ^ h[14] ^ h[22] ^ h[30] ^ w[6] ^ w[14] ^ w[22] ^ w[30];
		h[7] = h[7] ^ h[15] ^ h[23] ^ h[31] ^ w[7] ^ w[15] ^ w[23] ^ w[31];
	}

	static inline void final512(uint64_t* h, uint64_t* w)
	{
		h[0] = h[0] ^ h[16] ^ w[0] ^ w[16];
		h[1] = h[1] ^ h[17] ^ w[1] ^ w[17];
		h[2] = h[2] ^ h[18] ^ w[2] ^ w[18];
		h[3] = h[3] ^ h[19] ^ w[3] ^ w[19];
		h[4] = h[4] ^ h[20] ^ w[4] ^ w[20];
		h[5] = h[5] ^ h[21] ^ w[5] ^ w[21];
		h[6] = h[6] ^ h[22] ^ w[6] ^ w[22];
		h[7] = h[7] ^ h[23] ^ w[7] ^ w[23];
		h[8] = h[8] ^ h[24] ^ w[8] ^ w[24];
		h[9] = h[9] ^ h[25] ^ w[9] ^ w[25];
		h[10] = h[10] ^ h[26] ^ w[10] ^ w[26];
		h[11] = h[11] ^ h[27] ^ w[11] ^ w[27];
		h[12] = h[12] ^ h[28] ^ w[12] ^ w[28];
		h[13] = h[13] ^ h[29] ^ w[13] ^ w[29];
		h[14] = h[14] ^ h[30] ^ w[14] ^ w[30];
		h[15] = h[15] ^ h[31] ^ w[15] ^ w[31];
	}

}

template<size_t HS = 0>
class echo_provider
{
public:
	static const bool is_xof = false;

	template<size_t hss=HS, typename std::enable_if<hss == 0>::type* = nullptr>
	echo_provider(size_t hashsize)
		: hs(hashsize)
	{
		validate_hash_size(hashsize, 512);
		zero_memory(salt);
	}

	template<size_t hss=HS, typename std::enable_if<hss != 0>::type* = nullptr>
	echo_provider()
		: hs(hss)
	{
		static_assert(hss <= 512 && hss > 0 && hss % 8 == 0, "invalid hash size");
		zero_memory(salt);
	}

	~echo_provider()
	{
		clear();
	}

	inline void init()
	{
		pos = 0;
		total = 0;
		memset(&h[0], 0, sizeof(uint64_t)*32);

		for (int i = 0; i < (hs > 256 ? 8 : 4); i++) 
		{
			h[2 * i] = hs;
			h[2 * i + 1] = 0;
		}
	}

	inline void set_salt(const unsigned char* s, size_t salt_len)
	{
		if (salt_len && salt_len != 16)
			throw std::runtime_error("invalid salt length");

		if (salt_len)
			load_le_block(salt.data(), s, 2);
		else
			memset(salt.data(), 0, 16);
	}

	inline void update(const unsigned char* data, size_t len)
	{
		detail::absorb_bytes(data, len, block_bytes(), block_bytes(), msg_buf(), pos, total,
			[this](const unsigned char* data, size_t num_blks) { transform(data, num_blks, true, static_cast<uint64_t>(block_bytes()) * num_blks); });
	}

	inline void final(unsigned char* hash)
	{
		unsigned char* mbuf = msg_buf();
		total += pos * 8;
		mbuf[pos++] = 0x80;
		size_t limit = block_bytes();
		if (pos > limit - 18)
		{
			if (limit != pos)
				memset(&mbuf[pos], 0, limit - pos);
			transform(mbuf, 1, true, 0);
			pos = 0;
		}
		memset(&mbuf[pos], 0, limit - 18 - pos);
		uint16_t hsize = static_cast<uint16_t>(hs);
		store_le<uint16_t>(&mbuf[limit - 18], hsize);
		store_le<uint64_t>(&mbuf[limit - 16], total);
		memset(&mbuf[limit - 8], 0, 8);
		transform(mbuf, 1, pos > 1, 0);

		store_le_bytes(hash, h.data(), 0, hash_size() / 8);
	}

	inline void clear()
	{
		zero_memory(h);
#if DIGESTPP_BIG_ENDIAN
		zero_memory(m);
#endif
		zero_memory(salt);
	}

	inline size_t hash_size() const { return hs; }

private:
	inline size_t block_bytes() const { return (hs > 256 ? 1024 : 1536) / 8; }

	inline unsigned char* msg_buf()
	{
#if DIGESTPP_BIG_ENDIAN
		return m.data();
#else
		return reinterpret_cast<unsigned char*>(h.data()) + 256 - block_bytes();
#endif
	}

	inline void transform(const unsigned char* mp, size_t num_blks, bool addedbits, uint64_t addtototal)
	{
#if !DIGESTPP_BIG_ENDIAN
		unsigned char* mbuf = msg_buf();
#endif
		for (size_t blk = 0; blk < num_blks; blk++)
		{
			uint64_t w[32];

			uint64_t counter = 0;
			if (addedbits)
			{
				uint64_t delta = std::min(addtototal, static_cast<uint64_t>(block_bytes()));
				counter = total + (static_cast<uint64_t>(blk) * block_bytes() + delta) * 8;
				addtototal -= delta;
#if !DIGESTPP_BIG_ENDIAN
				if (mbuf != mp)
					memmove(mbuf, mp + block_bytes() * blk, delta);
#endif
			}
#if DIGESTPP_BIG_ENDIAN
			load_le_block(&h[32 - block_bytes() / 8], mp + block_bytes() * blk, block_bytes() / 8);
#endif
			memcpy(w, h.data(), sizeof(w));
			int rounds = hs > 256 ? 10 : 8;
#if DIGESTPP_CONSTANT_TIME
			echo_functions::ct_transform_rounds(w, salt.data(), counter, rounds);
#else
			for (int l = 0; l < rounds; l++)
			{
				echo_functions::sub_words(w, salt.data(), counter);
				echo_functions::shift_rows(w);
				echo_functions::mix_columns(w);
			}
#endif

			if (hs <= 256)
				echo_functions::final256(h.data(), w);
			else
				echo_functions::final512(h.data(), w);
		}
	}

	std::array<uint64_t, 32> h;
#if DIGESTPP_BIG_ENDIAN
	std::array<unsigned char, 192> m;
#endif
	std::array<uint64_t, 2> salt;
	size_t hs;
	size_t pos;
	uint64_t total;

};

} // namespace detail

} // namespace digestpp

#endif
