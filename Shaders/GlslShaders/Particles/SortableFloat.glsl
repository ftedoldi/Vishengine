// Floats as unsigned integers that are in the same order, which atomicMin and atomicMax compare.

// Larger when the float is: the bits of a positive float already are, after the ones of the negative floats, which are the other way
// around.
uint Sortable(const float value) {
    const uint bits = floatBitsToUint(value);
    return (bits & 0x80000000u) != 0u ? ~bits : bits | 0x80000000u;
}

// The float that Sortable() made this integer of.
float FromSortable(const uint sortable) {
    return uintBitsToFloat((sortable & 0x80000000u) != 0u ? sortable ^ 0x80000000u : ~sortable);
}
