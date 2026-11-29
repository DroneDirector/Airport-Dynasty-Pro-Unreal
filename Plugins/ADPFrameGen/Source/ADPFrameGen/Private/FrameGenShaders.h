// The frame generation's shaders (compiled once at start with Windows' own shader compiler): each a small compute
// pass on the graphics card. Written from scratch for Airport Dynasty Pro.
//  Convert  the real frame into our working copy (the display's own format)
//  Luma4    brightness at a quarter of the size (each 4x4 block averaged): what the motion search compares
//  Down2    half that size again (the coarser search levels)
//  Flow     the motion search at one level: for each point, where its 5x5 patch was in the previous frame, searched
//           round the coarser level's answer (a small cost for longer jumps keeps flat areas still)
//  Smooth   the motion evened out (a 3x3 average weighted by how alike the neighbours are)
//  Interp   the in-between frame: each point taken half-way back along its motion from the new frame and half-way
//           forward from the old one, blended; what didn't change at all (the menus, the information boxes, still
//           parts of the picture) stays exactly as it is. The motion first of all comes from the engine itself (to-do
//           387, the way NVIDIA's and AMD's frame generation work: the velocity buffer and the depth, exact for every
//           pixel, T3); the motion found from the pictures stays for what the engine has none for (shadows,
//           reflections, glints). Where old and new still disagree (a strobe flashing, a lamp switching) it is the
//           new frame at its exact place, never two half-bright copies
#pragma once

static const char* GFrameGenHlsl = R"HLSL(
cbuffer C : register(b0) { uint2 Size; uint2 Src; float4 P; };
Texture2D<float4> T0 : register(t0);
Texture2D<float4> T1 : register(t1);
Texture2D<float4> T2 : register(t2);
Texture2D<float4> T3 : register(t3);   // the engine's motion (old place - new place, px; z = 1 where known, w = depth), P.z = 1 when given
Texture2D<uint> T4 : register(t4);     // that motion moved to the half-way moment (Splat): which new-frame pixel lands here, 0 = none
RWTexture2D<float4> U0 : register(u0);
RWTexture2D<uint> UI : register(u0);   // (the same slot, for the half-way motion passes)
SamplerState S : register(s0);

float Luma(float3 c) { return dot(c, float3(0.299, 0.587, 0.114)); }

[numthreads(8, 8, 1)] void Convert(uint3 id : SV_DispatchThreadID)
{
	if (any(id.xy >= Size)) return;
	U0[id.xy] = float4(T0[id.xy].rgb, 1);
}

[numthreads(8, 8, 1)] void Luma4(uint3 id : SV_DispatchThreadID)
{
	if (any(id.xy >= Size)) return;
	float s = 0;
	[unroll] for (int y = 0; y < 4; y++) [unroll] for (int x = 0; x < 4; x++)
		s += Luma(T0[min(id.xy * 4 + uint2(x, y), Src - 1)].rgb);
	U0[id.xy] = float4(s / 16, 0, 0, 0);
}

[numthreads(8, 8, 1)] void Down2(uint3 id : SV_DispatchThreadID)
{
	if (any(id.xy >= Size)) return;
	uint2 b = id.xy * 2;
	float s = T0[min(b, Src - 1)].x + T0[min(b + uint2(1, 0), Src - 1)].x + T0[min(b + uint2(0, 1), Src - 1)].x + T0[min(b + 1, Src - 1)].x;
	U0[id.xy] = float4(s / 4, 0, 0, 0);
}

float At(Texture2D<float4> t, int2 p) { return t[clamp(p, int2(0, 0), int2(Size) - 1)].x; }

[numthreads(8, 8, 1)] void Flow(uint3 id : SV_DispatchThreadID)
{
	if (any(id.xy >= Size)) return;
	int2 p = int2(id.xy);
	// the coarser level's answer, twice as long here (none on the coarsest level)
	float2 init = P.w > 0 ? T2.SampleLevel(S, (float2(p) + 0.5) / float2(Size), 0).xy * 2 : float2(0, 0);
	int2 i0 = int2(round(init));
	int r = int(P.x);
	float best = 1e9; int2 bd = int2(0, 0);
	for (int dy = -r; dy <= r; dy++)
		for (int dx = -r; dx <= r; dx++)
		{
			int2 d = i0 + int2(dx, dy);
			float c = 0;
			[unroll] for (int ky = -2; ky <= 2; ky++)
				[unroll] for (int kx = -2; kx <= 2; kx++)
					c += abs(At(T0, p + int2(kx, ky)) - At(T1, p + int2(kx, ky) + d));
			c += P.y * length(float2(d));
			if (c < best) { best = c; bd = d; }
		}
	U0[id.xy] = float4(float2(bd), best, 0);
}

[numthreads(8, 8, 1)] void Smooth(uint3 id : SV_DispatchThreadID)
{
	if (any(id.xy >= Size)) return;
	int2 p = int2(id.xy);
	float2 c = T0[p].xy, s = 0; float w = 0;
	[unroll] for (int y = -1; y <= 1; y++) [unroll] for (int x = -1; x <= 1; x++)
	{
		float2 f = T0[clamp(p + int2(x, y), int2(0, 0), int2(Size) - 1)].xy;
		float k = 1 / (1 + dot(f - c, f - c));
		s += f * k; w += k;
	}
	U0[id.xy] = float4(s / w, 0, 0);
}

// the engine's motion moved to the half-way moment, the way NVIDIA's and AMD's frame generation do it: every pixel of the
// new frame goes half-way back along its motion and claims the 2x2 pixels round where it lands; where two land on the same
// pixel the nearer one wins (depth in the top 9 bits, the pixel it came from below: 12 bits x, 11 bits y)
[numthreads(8, 8, 1)] void SplatClear(uint3 id : SV_DispatchThreadID)
{
	if (any(id.xy >= Size)) return;
	UI[id.xy] = 0;
}
[numthreads(8, 8, 1)] void Splat(uint3 id : SV_DispatchThreadID)
{
	if (any(id.xy >= Size) || any(id.xy >= uint2(4096, 2048))) return;
	float4 m = T3[id.xy];
	if (m.z < 0.5) return;
	float2 at = float2(id.xy) + 0.5 + 0.5 * m.xy;   // its place at the half-way moment
	float z = max(m.w, 1e-12);
	uint q = uint(saturate((log2(z) + 24.0) / 24.0) * 510.0) + 1;   // (reversed depth: larger = nearer)
	uint key = (q << 23) | (id.y << 12) | id.x;
	int2 b = int2(floor(at - 0.5));
	[unroll] for (int y = 0; y < 2; y++) [unroll] for (int x = 0; x < 2; x++)
	{
		int2 t = b + int2(x, y);
		if (all(t >= 0) && all(t < int2(Size))) InterlockedMax(UI[t], key);
	}
}

// (owner 11-28 phone clip: wingtip lamps flickered - the in-between frame read between pixels, which turned a 1-2 px
//  lamp or a thin window frame into a dimmer, wider blob; drawn frame sharp, in-between soft, 30 times a second. Whole
//  pixels keep it as sharp and bright as in the drawn frames; the half-pixel place error does not show)
float3 Pick(Texture2D<float4> T, float2 uv) { int2 p = clamp(int2(floor(uv * float2(Size))), int2(0, 0), int2(Size) - 1); return T.Load(int3(p, 0)).rgb; }

[numthreads(8, 8, 1)] void Interp(uint3 id : SV_DispatchThreadID)
{
	if (any(id.xy >= Size)) return;
	float3 o = T0[id.xy].rgb, n = T1[id.xy].rgb;
	// nothing changed here: exactly as it is (menus, boxes, still parts of the picture)
	if (all(o == n)) { U0[id.xy] = float4(n, 1); return; }
	float2 uv = (float2(id.xy) + 0.5) / float2(Size);
	// (owner 11-28: windows and lamps broke up while moving - one motion per 4x4 block gave a lamp or a window frame the
	//  motion of the sky behind it, and the misfit fell back to raw blocks of the new frame. Now each point tries the
	//  motion of its own block, of the 8 blocks round it and none at all, and keeps the one that lines the two frames up
	//  best here, in full colour: a lamp or a frame moves with the aircraft or the building it is on)
	uint fw, fh; T2.GetDimensions(fw, fh);
	int2 q = int2(id.xy / 4);
	float2 f0 = T2.SampleLevel(S, uv, 0).xy * 4;
	// (to-do 387: the engine's own motion - this point's, and the one of the point it lands on half-way back in the new
	//  frame, so a moving edge takes the motion of what is really there at the in-between time)
	const bool hasMv = P.z > 0.5 && T3[id.xy].z > 0.5;
	float2 mv1 = 0, mv2 = 0, ms = 0; bool hasMs = false;
	if (P.z > 0.5)
	{
		// the motion of what is really here at the half-way moment (moved there by Splat), the best first guess
		uint key = T4[id.xy];
		if (key != 0) { uint2 src = uint2(key & 0xFFF, (key >> 12) & 0x7FF); float4 m = T3[min(src, Size - 1)]; if (m.z > 0.5) { ms = m.xy; hasMs = true; } }
	}
	if (hasMv)
	{
		mv1 = T3[id.xy].xy;
		int2 p2 = clamp(int2(round(float2(id.xy) - 0.5 * mv1)), int2(0, 0), int2(Size) - 1);
		float4 m2 = T3[p2];
		mv2 = m2.z > 0.5 ? m2.xy : mv1;
	}
	const float2 ref = hasMs ? ms : (hasMv ? mv1 : f0);
	const bool hasEng = hasMs || hasMv;
	// (11-28 run 2: a moving sun glint on the tail cone still shattered - each point chose alone, so next-door points
	//  took different blocks' motions. Now each motion is judged on a small patch (the point and four round it, 2 px
	//  out), so neighbours agree, and a near tie goes to the smooth motion)
	float2 px = 1.0 / float2(Size);
	float bestC = 1e9; float3 ba = n, bb = n; float3 sa = n, sb = n;
	[unroll] for (int c = -1; c < 13; c++)
	{
		if (c == -1 && !hasMs) continue;
		if ((c == 0 || c == 1) && !hasMv) continue;
		float2 f;
		if (c == -1) f = ms;
		else if (c == 0) f = mv1;
		else if (c == 1) f = mv2;
		else if (c == 2) f = f0;
		else if (c == 12) f = float2(0, 0);
		else { uint k = uint(c - 3); int2 off = int2(int(k % 3) - 1, int(k / 3) - 1); f = T2[clamp(q + off, int2(0, 0), int2(fw, fh) - 1)].xy * 4; }
		float2 h = 0.5 * f / float2(Size);
		float3 a = Pick(T0, uv + h);    // the old frame, half-way forward
		float3 b = Pick(T1, uv - h);    // the new frame, half-way back
		float3 d = abs(a - b);
		float cost = (d.r + d.g + d.b) * 2;
		[unroll] for (int t = 0; t < 4; t++)
		{
			float2 o2 = float2(t == 0 ? -2 : (t == 1 ? 2 : 0), t == 2 ? -2 : (t == 3 ? 2 : 0)) * px;
			float3 e = abs(Pick(T0, uv + o2 + h) - Pick(T1, uv + o2 - h));
			cost += (e.r + e.g + e.b) * 0.5;
		}
		// the engine's motion wins a near tie: the picture search only takes over where it lines up clearly better
		cost = cost * 0.25 + 0.004 * length(f - ref) + (hasEng && c >= 2 ? 0.01 : 0);
		if (c == (hasMs ? -1 : (hasMv ? 0 : 2))) { sa = a; sb = b; }
		if (cost < bestC) { bestC = cost; ba = a; bb = b; }
	}
	// where even the best still disagrees (a strobe flashing, a glint or a lamp with its own movement, glass
	// reflections) no raw blocks: one copy only (the new frame along the engine's motion, else the smooth one), never
	// two half-bright ones, eased in from 0.1 to 0.3
	float k = smoothstep(0.1, 0.3, bestC);
	U0[id.xy] = float4(lerp((ba + bb) * 0.5, sb, k), 1);
}
)HLSL";
