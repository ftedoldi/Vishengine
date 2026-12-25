// Where a surface faces, in an image whose channels go from 0 to 1: VE::RenderFormats::Normal.

// direction: of any length.
vec3 EncodeNormal(const vec3 direction) {
    return normalize(direction) * 0.5 + 0.5;
}

vec3 DecodeNormal(const vec3 encoded) {
    return normalize(encoded * 2.0 - 1.0);
}
