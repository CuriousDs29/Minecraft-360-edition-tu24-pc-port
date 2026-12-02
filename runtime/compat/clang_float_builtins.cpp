#include <bit>
#include <cmath>
#include <cstdint>

#if defined(_WIN32)
// clang-cl emits these compiler-rt entry points for PPC float conversions.
// The Windows runner's Clang distribution does not link the builtins archive
// automatically, so provide the two required ABI helpers here.
extern "C" float roundevenf(float value) {
    if (!std::isfinite(value) || value == 0.0f) return value;
    const float lower = std::floor(value);
    const float fraction = value - lower;
    if (fraction < 0.5f) return lower;
    if (fraction > 0.5f) return lower + 1.0f;
    return std::fmod(std::fabs(lower), 2.0f) == 0.0f ? lower : lower + 1.0f;
}

extern "C" uint16_t __truncsfhf2(float value) {
    const uint32_t bits = std::bit_cast<uint32_t>(value);
    const uint16_t sign = static_cast<uint16_t>((bits >> 16) & 0x8000u);
    const uint32_t exponent = (bits >> 23) & 0xFFu;
    const uint32_t mantissa = bits & 0x7FFFFFu;

    if (exponent == 0xFFu) {
        if (mantissa == 0) return static_cast<uint16_t>(sign | 0x7C00u);
        uint16_t payload = static_cast<uint16_t>(mantissa >> 13);
        payload = static_cast<uint16_t>(payload | 0x0200u); // quiet NaN
        return static_cast<uint16_t>(sign | 0x7C00u | payload);
    }

    const int half_exponent = static_cast<int>(exponent) - 127 + 15;
    if (half_exponent >= 31) return static_cast<uint16_t>(sign | 0x7C00u);

    if (half_exponent <= 0) {
        if (half_exponent < -10) return sign;
        const uint32_t significand = mantissa | 0x800000u;
        const unsigned shift = static_cast<unsigned>(14 - half_exponent);
        uint32_t rounded = significand >> shift;
        const uint32_t remainder_mask = (uint32_t{1} << shift) - 1u;
        const uint32_t remainder = significand & remainder_mask;
        const uint32_t halfway = uint32_t{1} << (shift - 1u);
        if (remainder > halfway || (remainder == halfway && (rounded & 1u))) ++rounded;
        return static_cast<uint16_t>(sign | static_cast<uint16_t>(rounded));
    }

    uint32_t half_mantissa = mantissa >> 13;
    uint32_t half_exp_bits = static_cast<uint32_t>(half_exponent) << 10;
    const uint32_t remainder = mantissa & 0x1FFFu;
    if (remainder > 0x1000u || (remainder == 0x1000u && (half_mantissa & 1u))) {
        ++half_mantissa;
        if (half_mantissa == 0x400u) {
            half_mantissa = 0;
            half_exp_bits += 0x400u;
            if (half_exp_bits >= 0x7C00u) return static_cast<uint16_t>(sign | 0x7C00u);
        }
    }
    return static_cast<uint16_t>(sign | half_exp_bits | half_mantissa);
}
#endif
