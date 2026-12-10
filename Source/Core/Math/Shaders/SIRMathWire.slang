// SIREngine MPLv2; see Core/Math headers for license.
// Version-1 little-endian BVH page ABI. Page offsets must be 4-byte aligned.
// Input pages must be host-validated and pinned for the entire dispatch.
// An uncertain result must retain the candidate, not cull it.
struct SIRBVHShaderPage
{
    float3 origin;
    float3 scale;
    uint nodes, links, indices, masks, bytes, primitiveBase;
    uint nodeCount, linkCount, primitiveCount, root;
    uint width, precision, flags, rootMask;
};
uint readBVHBits(ByteAddressBuffer data, uint address, uint bytes)
{
    uint aligned = address & ~3u;
    uint shift = (address & 3u) * 8u;
    uint word = data.Load(aligned) >> shift;
    // All fields are 1/2/4-byte aligned in the page ABI.
    return bytes == 4 ? word : word & ((1u << (bytes * 8u)) - 1u);
}
SIRBVHShaderPage readBVHPage(ByteAddressBuffer data, uint base)
{
    SIRBVHShaderPage p;
    p.origin = asfloat(data.Load3(base));
    p.scale = asfloat(data.Load3(base + 12));
    p.nodes = data.Load(base + 24); p.links = data.Load(base + 28);
    p.indices = data.Load(base + 32); p.masks = data.Load(base + 36);
    p.bytes = data.Load(base + 40); p.primitiveBase = data.Load(base + 44);
    uint counts = data.Load(base + 48), roots = data.Load(base + 52), format = data.Load(base + 56);
    p.nodeCount = counts & 65535u; p.linkCount = counts >> 16;
    p.primitiveCount = roots & 65535u; p.root = roots >> 16;
    p.width = format & 255u; p.precision = (format >> 8) & 255u;
    p.flags = (format >> 16) & 255u; p.rootMask = data.Load(base + 60) & 255u;
    return p;
}
uint bvhRefType(uint ref) { return ref >> 14; }
uint bvhRefIndex(uint ref) { return ref & 16383u; }
uint bvhLeafStart(uint ref) { return ref & 4095u; }
uint bvhLeafCount(uint ref) { return ((ref >> 12) & 3u) + 1u; }
uint bvhPrimitiveID(ByteAddressBuffer data, uint base, SIRBVHShaderPage p, uint index)
{
    if ((p.flags & 4u) != 0) return p.primitiveBase + index;
    if ((p.flags & 2u) != 0) return p.primitiveBase + readBVHBits(data, base + p.indices + 2u * index, 2u);
    return data.Load(base + p.indices + 4u * index);
}
float outwardFloat(float value, bool upper)
{
    // Widen to a normal value around zero to tolerate FTZ on consumers.
    if (abs(value) <= asfloat(0x00800000u)) return upper ? asfloat(0x01000000u) : -asfloat(0x01000000u);
    uint bits = asuint(value);
    bool increment = (value > 0.0) == upper;
    return asfloat(increment ? bits + 1u : bits - 1u);
}
bool decodeBVHChild(ByteAddressBuffer data, uint base, SIRBVHShaderPage p, uint node, uint slot, out uint ref, out float3 lower, out float3 upper)
{
    uint bytes = p.precision / 8u;
    uint address = base + p.nodes + node * p.width * (6u * bytes + 2u);
    ref = readBVHBits(data, address + 6u * p.width * bytes + 2u * slot, 2u);
    lower = float3(-3.402823466e38, -3.402823466e38, -3.402823466e38);
    upper = -lower;
    if (ref == 65535u) return true;
    for (uint axis = 0; axis < 3u; ++axis)
    {
        uint lo = readBVHBits(data, address + (2u * axis * p.width + slot) * bytes, bytes);
        uint hi = readBVHBits(data, address + ((2u * axis + 1u) * p.width + slot) * bytes, bytes);
        // Power-of-two scales multiply exactly in the normal FP32 range.
        // Subnormal/overflow cases are conservatively reported as uncertain.
        if (p.scale[axis] < asfloat(0x00800000u) || (asuint(p.origin[axis]) & 0x7fffffffu) < 0x00800000u && (asuint(p.origin[axis]) & 0x7fffffffu) != 0u) return false;
        precise float lowProduct = float(lo) * p.scale[axis];
        precise float highProduct = float(hi) * p.scale[axis];
        precise float l = p.origin[axis] + lowProduct;
        precise float h = p.origin[axis] + highProduct;
        if (!isfinite(l) || !isfinite(h)) return false;
        lower[axis] = outwardFloat(l, false); upper[axis] = outwardFloat(h, true);
    }
    return true;
}
// Explicit row-vector semantics. Compile Slang with row-major matrix storage;
// for raw buffers use four individually loaded float4 rows, not reflection assumptions.
float4 transformRowVector(float4 v, float4 row0, float4 row1, float4 row2, float4 row3)
{
    return v.x * row0 + v.y * row1 + v.z * row2 + v.w * row3;
}
