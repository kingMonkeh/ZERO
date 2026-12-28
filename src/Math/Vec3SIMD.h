#pragma once

#include <simde/x86/sse2.h>

struct Vec3SIMD {
  simde__m128 x;
  simde__m128 y;
  simde__m128 z;

  Vec3SIMD operator+ (const Vec3SIMD& other) const {
    return {
      simde_mm_add_ps(x, other.x),
      simde_mm_add_ps(y, other.y),
      simde_mm_add_ps(z, other.z)
    };
  }

  Vec3SIMD operator- (const Vec3SIMD& other) const {
    return {
      simde_mm_sub_ps(x, other.x),
      simde_mm_sub_ps(y, other.y),
      simde_mm_sub_ps(z, other.z)
    };
  }

  Vec3SIMD operator* (const simde__m128& scalar) const {
    return {
      simde_mm_mul_ps(x, scalar),
      simde_mm_mul_ps(y, scalar),
      simde_mm_mul_ps(z, scalar)
    };
  }

  simde__m128 dot (const Vec3SIMD& other) const {
    return simde_mm_add_ps(
      simde_mm_add_ps(
        simde_mm_mul_ps(x, other.x),
        simde_mm_mul_ps(y, other.y)
      ),
      simde_mm_mul_ps(z, other.z)
    );
  }

  Vec3SIMD normalized () const {
    simde__m128 epsilonSquared = simde_mm_set1_ps(1e-12f);
    simde__m128 half = simde_mm_set1_ps(0.5f);
    simde__m128 onePointFive = simde_mm_set1_ps(1.5f);

    simde__m128 lengthSquared = this->dot(*this);
    simde__m128 safeLengthSquared = simde_mm_max_ps(lengthSquared, epsilonSquared);

    simde__m128 invLength = simde_mm_rsqrt_ps(safeLengthSquared);

    // Newton-Raphson refinement
    simde__m128 correction = simde_mm_sub_ps(
      onePointFive,
      simde_mm_mul_ps(
        half,
        simde_mm_mul_ps(
          safeLengthSquared,
          simde_mm_mul_ps(invLength, invLength)
        )
      )
    );

    invLength = simde_mm_mul_ps(invLength, correction);

    // Prevent division by zero for near-zero vectors
    simde__m128 valid = simde_mm_cmpge_ps(lengthSquared, epsilonSquared);
    invLength = simde_mm_and_ps(invLength, valid);

    return *this * invLength;
  }

};
