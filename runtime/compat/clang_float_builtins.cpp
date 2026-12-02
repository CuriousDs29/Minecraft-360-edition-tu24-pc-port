#include <bit>
#include <cstdint>

#if defined(_WIN32)
// clang-cl emits these compiler-rt entry points for PPC float conversions.
// The Windows runner's Clang distribution does not link the builtins archive
// automatically, so provide the two required ABI helpers here.
extern "C" float roundevenf(float value) {
    const uint32_t bits = std::bit_cast<uint32_t>(value);
    const uint32_t sign = bits & 0x80000000u;
    const uint32_t exponent = (bits >> 23) & 0xFFu;
    if (exponent == 0xFFu) return value;

    const int unbiased_exponent = exponent == 0
        ? -126 : static_cast<int>(exponent) - 127;
    if (unbiased_exponent < -1) return std::bit_cast<float>(sign);
    if (unbiased_exponent == -1) {
        const uint32_t magnitude = bits & 0x7FFFFFFFu;
        return std::bit_cast<float>(sign | (magnitude > 0x3F000000u ? 0x3F800000u : 0u));
    }
    if (unbiased_exponent >= 23) return value;

    const unsigned shift = static_cast<unsigned>(23 - unbiased_exponent);
    const uint32_t fractional_mask = (uint32_t{1} << shift) - 1u;
    const uint32_t fraction = bits & fractional_mask;
    const uint32_t halfway = uint32_t{1} << (shift - 1u);
    uint32_t rounded = bits & ~fractional_mask;
    const bool integer_is_odd = ((rounded >> shift) & 1u) != 0;
    if (fraction > halfway || (fraction == halfway && integer_is_odd))
        rounded += uint32_t{1} << shift;
    return std::bit_cast<float>(rounded);
}

extern "C" _Float16 __truncsfhf2(float value) {
    const uint32_t bits = std::bit_cast<uint32_t>(value);
    const uint16_t sign = static_cast<uint16_t>((bits >> 16) & 0x8000u);
    const uint32_t exponent = (bits >> 23) & 0xFFu;
    const uint32_t mantissa = bits & 0x7FFFFFu;
    uint16_t result = sign;

    if (exponent == 0xFFu) {
        if (mantissa == 0) result = static_cast<uint16_t>(sign | 0x7C00u);
        else result = static_cast<uint16_t>(sign | 0x7C00u | (mantissa >> 13) | 0x0200u);
        return __builtin_bit_cast(_Float16, result);
    }

    const int half_exponent = static_cast<int>(exponent) - 127 + 15;
    if (half_exponent >= 31) {
        result = static_cast<uint16_t>(sign | 0x7C00u);
        return __builtin_bit_cast(_Float16, result);
    }

    if (half_exponent <= 0) {
        if (half_exponent < -10) return __builtin_bit_cast(_Float16, result);
        const uint32_t significand = mantissa | 0x800000u;
        const unsigned shift = static_cast<unsigned>(14 - half_exponent);
        uint32_t rounded = significand >> shift;
        const uint32_t remainder_mask = (uint32_t{1} << shift) - 1u;
        const uint32_t remainder = significand & remainder_mask;
        const uint32_t halfway = uint32_t{1} << (shift - 1u);
        if (remainder > halfway || (remainder == halfway && (rounded & 1u))) ++rounded;
        result = static_cast<uint16_t>(sign | static_cast<uint16_t>(rounded));
        return __builtin_bit_cast(_Float16, result);
    }

    uint32_t half_mantissa = mantissa >> 13;
    uint32_t half_exp_bits = static_cast<uint32_t>(half_exponent) << 10;
    const uint32_t remainder = mantissa & 0x1FFFu;
    if (remainder > 0x1000u || (remainder == 0x1000u && (half_mantissa & 1u))) {
        ++half_mantissa;
        if (half_mantissa == 0x400u) {
            half_mantissa = 0;
            half_exp_bits += 0x400u;
            if (half_exp_bits >= 0x7C00u) {
                result = static_cast<uint16_t>(sign | 0x7C00u);
                return __builtin_bit_cast(_Float16, result);
            }
        }
    }
    result = static_cast<uint16_t>(sign | half_exp_bits | half_mantissa);
    return __builtin_bit_cast(_Float16, result);
}

extern "C" float __extendhfsf2(_Float16 value) {
    const uint16_t half = __builtin_bit_cast(uint16_t, value);
    const uint32_t sign = uint32_t(half & 0x8000u) << 16;
    const uint32_t exponent = (half >> 10) & 0x1Fu;
    uint32_t mantissa = half & 0x03FFu;
    uint32_t bits = sign;

    if (exponent == 0) {
        if (mantissa == 0) {
            bits = sign;
        } else {
            int unbiased_exponent = -14;
            while ((mantissa & 0x0400u) == 0) {
                mantissa <<= 1;
                --unbiased_exponent;
            }
            mantissa &= 0x03FFu;
            bits |= static_cast<uint32_t>(unbiased_exponent + 127) << 23;
            bits |= mantissa << 13;
        }
    } else if (exponent == 0x1Fu) {
        bits |= 0x7F800000u | (mantissa << 13);
    } else {
        bits |= (exponent - 15u + 127u) << 23;
        bits |= mantissa << 13;
    }
    return std::bit_cast<float>(bits);
}
#endif
