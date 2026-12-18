/*
This code is written by kerukuro and released into public domain.
*/

#ifndef DIGESTPP_DETAIL_CT_PRIMITIVES_HPP
#define DIGESTPP_DETAIL_CT_PRIMITIVES_HPP

#include <cstdint>
#include "functions.hpp"

namespace digestpp
{
namespace detail
{

// Swap bit sub-blocks between two 64-bit words in constant time.
static DIGESTPP_ALWAYS_INLINE void delta_swap_64(uint64_t& a, uint64_t& b, unsigned shift, uint64_t mask)
{
	uint64_t t = ((a >> shift) ^ b) & mask;
	b ^= t;
	a ^= t << shift;
}

// Endian-independent 64-byte (8 x uint64_t) <-> 8-bitplane transpose (exact involution).
// Input:  s[w] holds 8 bytes where byte b is at (s[w] >> (8 * b)) & 0xff.
// Output: s[k] holds bit k of all 64 bytes (for k = 0..7, s[0] = LSB, s[7] = MSB).
// Calling this function a second time restores the original byte-packed layout.
static inline void to_bitplanes_64(uint64_t s[8])
{
	// Stage 1: swap bit-index bit 2 with word-index bit 2
	delta_swap_64(s[0], s[4], 4, 0x0f0f0f0f0f0f0f0full);
	delta_swap_64(s[1], s[5], 4, 0x0f0f0f0f0f0f0f0full);
	delta_swap_64(s[2], s[6], 4, 0x0f0f0f0f0f0f0f0full);
	delta_swap_64(s[3], s[7], 4, 0x0f0f0f0f0f0f0f0full);

	// Stage 2: swap bit-index bit 1 with word-index bit 1
	delta_swap_64(s[0], s[2], 2, 0x3333333333333333ull);
	delta_swap_64(s[1], s[3], 2, 0x3333333333333333ull);
	delta_swap_64(s[4], s[6], 2, 0x3333333333333333ull);
	delta_swap_64(s[5], s[7], 2, 0x3333333333333333ull);

	// Stage 3: swap bit-index bit 0 with word-index bit 0
	delta_swap_64(s[0], s[1], 1, 0x5555555555555555ull);
	delta_swap_64(s[2], s[3], 1, 0x5555555555555555ull);
	delta_swap_64(s[4], s[5], 1, 0x5555555555555555ull);
	delta_swap_64(s[6], s[7], 1, 0x5555555555555555ull);
}

static inline void from_bitplanes_64(uint64_t s[8])
{
	to_bitplanes_64(s);
}

// Constant-time SWAR GF(2^8) doubling (multiplication by x mod (0x100 | Poly)) on 8 packed bytes.
// Poly = 0x1b for AES/ECHO/Groestl, 0x1d for Whirlpool/Kupyna.
template<uint8_t Poly>
static DIGESTPP_ALWAYS_INLINE uint64_t gf256_xtime_swar(uint64_t x)
{
	return ((x << 1) & 0xfefefefefefefefeull) ^ (((x >> 7) & 0x0101010101010101ull) * static_cast<uint64_t>(Poly));
}

// Constant-time SWAR GF(2^8) doubling on 4 packed bytes in a uint32_t.
template<uint8_t Poly>
static DIGESTPP_ALWAYS_INLINE uint32_t gf256_xtime_u32(uint32_t x)
{
	return ((x << 1) & 0xfefefefeu) ^ (((x >> 7) & 0x01010101u) * static_cast<uint32_t>(Poly));
}

// Bitsliced GF(2^8) doubling on 8 bitplanes (64 bytes in parallel) in 3 XORs.
// Poly = 0x1b (AES/ECHO/Groestl) or 0x1d (Whirlpool/Kupyna).
template<uint8_t Poly>
static DIGESTPP_ALWAYS_INLINE void ct_xtime_bs(uint64_t b[8])
{
	static_assert(Poly == 0x1b || Poly == 0x1d, "unsupported GF(2^8) polynomial");
	const uint64_t b7 = b[7];
	b[7] = b[6];
	b[6] = b[5];
	b[5] = b[4];
	b[4] = b[3] ^ b7;
	b[3] = b[2] ^ b7;
	b[2] = b[1] ^ (b7 & (0ull - static_cast<uint64_t>(Poly == 0x1d)));
	b[1] = b[0] ^ (b7 & (0ull - static_cast<uint64_t>(Poly == 0x1b)));
	b[0] = b7;
}

// Constant-time AES MixColumn on a 32-bit column c0 | (c1 << 8) | (c2 << 16) | (c3 << 24).
static DIGESTPP_ALWAYS_INLINE uint32_t ct_aes_mix_column(uint32_t col)
{
	uint32_t x = col ^ rotate_right(col, 16);
	uint32_t t = x ^ rotate_right(x, 8);
	uint32_t u = col ^ rotate_right(col, 8);
	return col ^ t ^ gf256_xtime_u32<0x1b>(u);
}

// 64-bit bitsliced Boyar-Peralta (2012) depth-16 AES S-box.
// Evaluates 64 AES S-boxes in parallel with zero branches and zero memory lookups.
// Bitplane convention: b[0] = LSB, b[7] = MSB of each byte.
static inline void ct_aes_sbox_bitsliced(uint64_t b[8])
{
	// Map to Boyar-Peralta notation (U0 = MSB, U7 = LSB)
	const uint64_t U0 = b[7];
	const uint64_t U1 = b[6];
	const uint64_t U2 = b[5];
	const uint64_t U3 = b[4];
	const uint64_t U4 = b[3];
	const uint64_t U5 = b[2];
	const uint64_t U6 = b[1];
	const uint64_t U7 = b[0];

	// Top linear transformation
	const uint64_t y14 = U3 ^ U5;
	const uint64_t y13 = U0 ^ U6;
	const uint64_t y9  = U0 ^ U3;
	const uint64_t y8  = U0 ^ U5;
	const uint64_t t0  = U1 ^ U2;
	const uint64_t y1  = t0 ^ U7;
	const uint64_t y4  = y1 ^ U3;
	const uint64_t y12 = y13 ^ y14;
	const uint64_t y2  = y1 ^ U0;
	const uint64_t y5  = y1 ^ U6;
	const uint64_t y3  = y5 ^ y8;
	const uint64_t t1  = U4 ^ y12;
	const uint64_t y15 = t1 ^ U5;
	const uint64_t y20 = t1 ^ U1;
	const uint64_t y6  = y15 ^ U7;
	const uint64_t y10 = y15 ^ t0;
	const uint64_t y11 = y20 ^ y9;
	const uint64_t y7  = U7 ^ y11;
	const uint64_t y17 = y10 ^ y11;
	const uint64_t y19 = y10 ^ y8;
	const uint64_t y16 = t0 ^ y11;
	const uint64_t y21 = y13 ^ y16;
	const uint64_t y18 = U0 ^ y16;

	// Middle non-linear GF(2^4) inversion
	const uint64_t t2  = y12 & y15;
	const uint64_t t3  = y3 & y6;
	const uint64_t t4  = t3 ^ t2;
	const uint64_t t5  = y4 & U7;
	const uint64_t t6  = t5 ^ t2;
	const uint64_t t7  = y13 & y16;
	const uint64_t t8  = y5 & y1;
	const uint64_t t9  = t8 ^ t7;
	const uint64_t t10 = y2 & y7;
	const uint64_t t11 = t10 ^ t7;
	const uint64_t t12 = y9 & y11;
	const uint64_t t13 = y14 & y17;
	const uint64_t t14 = t13 ^ t12;
	const uint64_t t15 = y8 & y10;
	const uint64_t t16 = t15 ^ t12;
	const uint64_t t17 = t4 ^ t14;
	const uint64_t t18 = t6 ^ t16;
	const uint64_t t19 = t9 ^ t14;
	const uint64_t t20 = t11 ^ t16;
	const uint64_t t21 = t17 ^ y20;
	const uint64_t t22 = t18 ^ y19;
	const uint64_t t23 = t19 ^ y21;
	const uint64_t t24 = t20 ^ y18;

	const uint64_t t25 = t21 ^ t22;
	const uint64_t t26 = t21 & t23;
	const uint64_t t27 = t24 ^ t26;
	const uint64_t t28 = t25 & t27;
	const uint64_t t29 = t28 ^ t22;
	const uint64_t t30 = t23 ^ t24;
	const uint64_t t31 = t22 ^ t26;
	const uint64_t t32 = t31 & t30;
	const uint64_t t33 = t32 ^ t24;
	const uint64_t t34 = t23 ^ t33;
	const uint64_t t35 = t27 ^ t33;
	const uint64_t t36 = t24 & t35;
	const uint64_t t37 = t36 ^ t34;
	const uint64_t t38 = t27 ^ t36;
	const uint64_t t39 = t29 & t38;
	const uint64_t t40 = t25 ^ t39;

	const uint64_t t41 = t40 ^ t37;
	const uint64_t t42 = t29 ^ t33;
	const uint64_t t43 = t29 ^ t40;
	const uint64_t t44 = t33 ^ t37;
	const uint64_t t45 = t42 ^ t41;
	const uint64_t z0  = t44 & y15;
	const uint64_t z1  = t37 & y6;
	const uint64_t z2  = t33 & U7;
	const uint64_t z3  = t43 & y16;
	const uint64_t z4  = t40 & y1;
	const uint64_t z5  = t29 & y7;
	const uint64_t z6  = t42 & y11;
	const uint64_t z7  = t45 & y17;
	const uint64_t z8  = t41 & y10;
	const uint64_t z9  = t44 & y12;
	const uint64_t z10 = t37 & y3;
	const uint64_t z11 = t33 & y4;
	const uint64_t z12 = t43 & y13;
	const uint64_t z13 = t40 & y5;
	const uint64_t z14 = t29 & y2;
	const uint64_t z15 = t42 & y9;
	const uint64_t z16 = t45 & y14;
	const uint64_t z17 = t41 & y8;

	// Bottom linear transformation + AES affine constant (0x63: NOT on S1, S2, S6, S7)
	const uint64_t t46 = z15 ^ z16;
	const uint64_t t47 = z10 ^ z11;
	const uint64_t t48 = z5 ^ z13;
	const uint64_t t49 = z9 ^ z10;
	const uint64_t t50 = z2 ^ z12;
	const uint64_t t51 = z2 ^ z5;
	const uint64_t t52 = z7 ^ z8;
	const uint64_t t53 = z0 ^ z3;
	const uint64_t t54 = z6 ^ z7;
	const uint64_t t55 = z16 ^ z17;
	const uint64_t t56 = z12 ^ t48;
	const uint64_t t57 = t50 ^ t53;
	const uint64_t t58 = z4 ^ t46;
	const uint64_t t59 = z3 ^ t54;
	const uint64_t t60 = t46 ^ t57;
	const uint64_t t61 = z14 ^ t57;
	const uint64_t t62 = t52 ^ t58;
	const uint64_t t63 = t49 ^ t58;
	const uint64_t t64 = z4 ^ t59;
	const uint64_t t65 = t61 ^ t62;
	const uint64_t t66 = z1 ^ t63;
	const uint64_t S0  = t59 ^ t63;
	const uint64_t S6  = ~(t56 ^ t62);
	const uint64_t S7  = ~(t48 ^ t60);
	const uint64_t t67 = t64 ^ t65;
	const uint64_t S3  = t53 ^ t66;
	const uint64_t S4  = t51 ^ t66;
	const uint64_t S5  = t47 ^ t65;
	const uint64_t S1  = ~(t64 ^ S3);
	const uint64_t S2  = ~(t55 ^ t67);

	b[7] = S0;
	b[6] = S1;
	b[5] = S2;
	b[4] = S3;
	b[3] = S4;
	b[2] = S5;
	b[1] = S6;
	b[0] = S7;
}

// Apply the AES S-box in constant time to 64 bytes stored in s[0..7].
static inline void ct_aes_sub_bytes_64(uint64_t s[8])
{
	to_bitplanes_64(s);
	ct_aes_sbox_bitsliced(s);
	from_bitplanes_64(s);
}

} // namespace detail
} // namespace digestpp

#endif // DIGESTPP_DETAIL_CT_PRIMITIVES_HPP
