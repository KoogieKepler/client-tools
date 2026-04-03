// ======================================================================
//
// SseMath.cpp
// Copyright 2002 Sony Online Entertainment, Inc.
// All Rights Reserved.
//
// ======================================================================

#include "sharedMath/FirstSharedMath.h"
#include "sharedMath/SseMath.h"

#include "sharedMath/Transform.h"
#include "sharedMath/Vector.h"

#include <immintrin.h> // SSE intrinsics

// ======================================================================

#define SSE_ALIGN  __declspec(align(16))
#define SSE_VARIABLE_COUNT 5

// ======================================================================

namespace
{
	SSE_ALIGN float sseVariable[SSE_VARIABLE_COUNT][4];
}

// ======================================================================
/**
 * Retrieve whether the hardware can do SSE math.
 *
 * @return  true if SSE math processing is available; false otherwise.
 */
#include <intrin.h>
#include <cstdint>

bool SseMath::canDoSseMath()
{
#if defined(_M_X64) || defined(__x86_64__)
    return true; // x64 Windows requires SSE2; OS saves XMM state.
#elif defined(_MSC_VER) && defined(_M_IX86)
    int cpuInfo[4] = {0,0,0,0};
    __cpuid(cpuInfo, 1);
    const uint32_t edx = static_cast<uint32_t>(cpuInfo[3]);
    return (edx & (1u << 25)) && (edx & (1u << 24)); // SSE + FXSR
#else
    return false;
#endif
}

// ----------------------------------------------------------------------

static inline float hsum4_ps(__m128 v)
{
	// Horizontal sum of 4 floats: ((v0+v1) + (v2+v3))
	__m128 shuf = _mm_movehdup_ps(v);        // (v1, v1, v3, v3)
	__m128 sums = _mm_add_ps(v, shuf);       // (v0+v1, v1+v1, v2+v3, v3+v3)
	shuf = _mm_movehl_ps(shuf, sums); // (v2+v3, v3+v3, ?, ?)
	sums = _mm_add_ss(sums, shuf);    // low = (v0+v1) + (v2+v3)
	return _mm_cvtss_f32(sums);
}

Vector SseMath::rotateTranslateScale_l2p(const Transform& transform,
	const Vector& vector,
	float scale)
{
	// Load transform rows (aligned like your movaps)
	const __m128 rowA = _mm_load_ps(reinterpret_cast<const float*>(&transform) + 0);  // a1 a2 a3 a4
	const __m128 rowB = _mm_load_ps(reinterpret_cast<const float*>(&transform) + 4);  // b1 b2 b3 b4
	const __m128 rowC = _mm_load_ps(reinterpret_cast<const float*>(&transform) + 8);  // c1 c2 c3 c4

	// Build [x y z 1]
	const __m128 v = _mm_set_ps(1.0f, vector.z, vector.y, vector.x);

	// Elementwise multiply (same as your asm), then scale ALL lanes (including translation lane)
	const __m128 s = _mm_set1_ps(scale);

	const __m128 ax = _mm_mul_ps(_mm_mul_ps(v, rowA), s);
	const __m128 by = _mm_mul_ps(_mm_mul_ps(v, rowB), s);
	const __m128 cz = _mm_mul_ps(_mm_mul_ps(v, rowC), s);

	// Your original code stores the products then scalar-sums 4 lanes.
	const float outX = hsum4_ps(ax);
	const float outY = hsum4_ps(by);
	const float outZ = hsum4_ps(cz);

	return Vector(outX, outY, outZ);
}

// ----------------------------------------------------------------------

static inline float hsum3_ps(__m128 v)
{
	// Sum x+y+z (ignore w)
	// v = [x y z w]
	__m128 shuf = _mm_movehdup_ps(v);        // [y y w w]  (SSE3)
	__m128 sums = _mm_add_ps(v, shuf);       // [x+y, y+y, z+w, w+w]
	shuf = _mm_movehl_ps(shuf, sums); // [z+w, w+w, ?, ?]
	sums = _mm_add_ss(sums, shuf);    // low = (x+y) + (z+w)
	return _mm_cvtss_f32(sums);              // since w==0, low == x+y+z
}

Vector SseMath::rotateScale_l2p(const Transform& transform,
	const Vector& vector,
	float scale)
{
	// Matches your movaps assumptions: 3 rows of 4 floats at +0/+16/+32, aligned.
	const __m128 rowA = _mm_load_ps(reinterpret_cast<const float*>(&transform) + 0);
	const __m128 rowB = _mm_load_ps(reinterpret_cast<const float*>(&transform) + 4);
	const __m128 rowC = _mm_load_ps(reinterpret_cast<const float*>(&transform) + 8);

	// v = [x y z 0]
	const __m128 v = _mm_set_ps(0.0f, vector.z, vector.y, vector.x);

	// Elementwise multiply per row (same as mulps xmm3,xmm0 etc.)
	__m128 ax = _mm_mul_ps(v, rowA);
	__m128 by = _mm_mul_ps(v, rowB);
	__m128 cz = _mm_mul_ps(v, rowC);

	// Scale (your asm scales lanes before summing)
	const __m128 s = _mm_set1_ps(scale);
	ax = _mm_mul_ps(ax, s);
	by = _mm_mul_ps(by, s);
	cz = _mm_mul_ps(cz, s);

	// Sum x+y+z lanes
	const float outX = hsum3_ps(ax);
	const float outY = hsum3_ps(by);
	const float outZ = hsum3_ps(cz);

	return Vector(outX, outY, outZ);
}

// ----------------------------------------------------------------------

static inline float hsum3_ps_w0(__m128 v)
{
	// Sum x+y+z assuming w is 0 (or ignored)
	// Implemented via hsum4 but with w masked to 0 for safety.
	const __m128 maskXYZ = _mm_castsi128_ps(_mm_set_epi32(0, -1, -1, -1));
	v = _mm_and_ps(v, maskXYZ);
	return hsum4_ps(v);
}

void SseMath::skinPositionNormal_l2p(const Transform& transform,
	const Vector& sourcePosition,
	const Vector& sourceNormal,
	float scale,
	Vector& destPosition,
	Vector& destNormal)
{
	// Load transform rows (aligned like movaps; switch to loadu if not guaranteed aligned)
	const __m128 rowA = _mm_load_ps(reinterpret_cast<const float*>(&transform) + 0);
	const __m128 rowB = _mm_load_ps(reinterpret_cast<const float*>(&transform) + 4);
	const __m128 rowC = _mm_load_ps(reinterpret_cast<const float*>(&transform) + 8);

	const __m128 s = _mm_set1_ps(scale);

	// ---- Position path: v = [x y z 1], sum 4 lanes (translation included, and scaled like your asm)
	const __m128 vp = _mm_set_ps(1.0f, sourcePosition.z, sourcePosition.y, sourcePosition.x);

	const __m128 px = _mm_mul_ps(_mm_mul_ps(vp, rowA), s);
	const __m128 py = _mm_mul_ps(_mm_mul_ps(vp, rowB), s);
	const __m128 pz = _mm_mul_ps(_mm_mul_ps(vp, rowC), s);

	destPosition.x = hsum4_ps(px);
	destPosition.y = hsum4_ps(py);
	destPosition.z = hsum4_ps(pz);

	// ---- Normal path: your original code sets w=1, but only sums xyz.
	// Preserve that by keeping w=1 in the multiply, then ignore w in the sum.
	const __m128 vn = _mm_set_ps(1.0f, sourceNormal.z, sourceNormal.y, sourceNormal.x);

	const __m128 nx = _mm_mul_ps(_mm_mul_ps(vn, rowA), s);
	const __m128 ny = _mm_mul_ps(_mm_mul_ps(vn, rowB), s);
	const __m128 nz = _mm_mul_ps(_mm_mul_ps(vn, rowC), s);

	destNormal.x = hsum3_ps_w0(nx);
	destNormal.y = hsum3_ps_w0(ny);
	destNormal.z = hsum3_ps_w0(nz);
}

// ----------------------------------------------------------------------

static inline float hsum3_ps_ignore_w(__m128 v)
{
	// Sum x+y+z, ignore w by masking it to 0 then summing 4 lanes.
	const __m128 maskXYZ = _mm_castsi128_ps(_mm_set_epi32(0, -1, -1, -1));
	v = _mm_and_ps(v, maskXYZ);
	return hsum4_ps(v);
}

void SseMath::skinPositionNormalAdd_l2p(const Transform& transform,
	const Vector& sourcePosition,
	const Vector& sourceNormal,
	float scale,
	Vector& destPosition,
	Vector& destNormal)
{
	// Load transform rows (aligned like movaps; use loadu if Transform isn't 16B aligned)
	const __m128 rowA = _mm_load_ps(reinterpret_cast<const float*>(&transform) + 0);
	const __m128 rowB = _mm_load_ps(reinterpret_cast<const float*>(&transform) + 4);
	const __m128 rowC = _mm_load_ps(reinterpret_cast<const float*>(&transform) + 8);

	const __m128 s = _mm_set1_ps(scale);

	// ---- Position: v = [x y z 1], sum 4 lanes (translation included; translation is scaled like your asm)
	const __m128 vp = _mm_set_ps(1.0f, sourcePosition.z, sourcePosition.y, sourcePosition.x);

	const __m128 px = _mm_mul_ps(_mm_mul_ps(vp, rowA), s);
	const __m128 py = _mm_mul_ps(_mm_mul_ps(vp, rowB), s);
	const __m128 pz = _mm_mul_ps(_mm_mul_ps(vp, rowC), s);

	destPosition.x += hsum4_ps(px);
	destPosition.y += hsum4_ps(py);
	destPosition.z += hsum4_ps(pz);

	// ---- Normal: your asm sets w=1 but only sums xyz. Preserve that.
	const __m128 vn = _mm_set_ps(1.0f, sourceNormal.z, sourceNormal.y, sourceNormal.x);

	const __m128 nx = _mm_mul_ps(_mm_mul_ps(vn, rowA), s);
	const __m128 ny = _mm_mul_ps(_mm_mul_ps(vn, rowB), s);
	const __m128 nz = _mm_mul_ps(_mm_mul_ps(vn, rowC), s);

	destNormal.x += hsum3_ps_ignore_w(nx);
	destNormal.y += hsum3_ps_ignore_w(ny);
	destNormal.z += hsum3_ps_ignore_w(nz);
}


// ======================================================================
