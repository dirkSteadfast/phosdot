// Sampling a paged texture atlas (TextureAtlasBuilder's paged layout).
//
// The atlas is a 1024x512 RG8 texture holding one 16-bit unit a texel, the low
// byte in red: declare it with filter_nearest and repeat_disable. A unit is
// 5:5:5 colour (red lowest) plus a semi-transparency bit; 0x0000 is
// transparent. A texture sits in a 256x256-texel window from its page's corner:
// 4- and 8-bit textures hold indices into a palette row, the first texel in a
// unit's lowest bits.

// The unit at a place in the atlas, in units.
uint paged_unit(sampler2D atlas, ivec2 place) {
	vec2 rg = texelFetch(atlas, place, 0).rg;
	uint lo = uint(round(rg.r * 255.0));
	uint hi = uint(round(rg.g * 255.0));
	return lo | (hi << 8u);
}

// A unit's colour; alpha 0 for the transparent unit, 0.5 where the
// semi-transparency bit is set on a colour.
vec4 paged_unit_color(uint unit) {
	if (unit == 0u) {
		return vec4(0.0);
	}
	vec3 rgb = vec3(float(unit & 31u), float((unit >> 5u) & 31u), float((unit >> 10u) & 31u)) / 31.0;
	bool semi = (unit & 0x8000u) != 0u && (unit & 0x7FFFu) != 0u;
	return vec4(rgb, semi ? 0.5 : 1.0);
}

// A texture window: the masked bits of a texel coordinate replaced by the
// offset's, so a power-of-two texture repeats inside its own square.
// mask = window size - 1 inverted within 0-255; e.g. a 32x32 texture at (64, 96)
// in its page: mask uvec2(224u), offset uvec2(64u, 96u).
uvec2 paged_window(uvec2 texel, uvec2 mask, uvec2 offset) {
	return (texel & ~mask) | (offset & mask);
}

// The unit for a texel of a texture: page_origin and palette in units,
// depth_bits 4, 8 or 16, the texel from the page's corner.
uint paged_fetch(sampler2D atlas, uvec2 texel, ivec2 page_origin, int depth_bits, ivec2 palette) {
	uvec2 t = texel & uvec2(255u);
	if (depth_bits == 16) {
		return paged_unit(atlas, page_origin + ivec2(t));
	}
	uint bits = uint(depth_bits);
	uint per_unit = 16u / bits;
	uint unit = paged_unit(atlas, page_origin + ivec2(int(t.x / per_unit), int(t.y)));
	uint index = (unit >> ((t.x % per_unit) * bits)) & ((1u << bits) - 1u);
	return paged_unit(atlas, palette + ivec2(int(index), 0));
}

// A texture's colour at uv, in texels from its page's corner (not 0-1), with
// a texture window (mask uvec2(0u) for none).
vec4 paged_sample(sampler2D atlas, vec2 uv_texels, ivec2 page_origin, int depth_bits, ivec2 palette, uvec2 window_mask, uvec2 window_offset) {
	uvec2 texel = paged_window(uvec2(ivec2(floor(uv_texels)) & ivec2(255)), window_mask, window_offset);
	return paged_unit_color(paged_fetch(atlas, texel, page_origin, depth_bits, palette));
}
