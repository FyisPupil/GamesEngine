#pragma once

// Port of the shared sprite shader (three.js ShaderMaterial flavour, GLSL ES 1.0) to
// desktop OpenGL 3.3 core:
//
//   attribute      -> in (vertex), layout locations instead of three.js auto-binding
//   varying        -> in / out
//   texture2D()    -> texture()
//   gl_FragColor   -> a declared out variable
//   ${Iu}          -> uPalRows (palette texture height, was baked into the JS template)
//
// viewMatrix / projectionMatrix are supplied by the renderer; the rest of the body is
// unchanged, including the SAFE_LOOKS guard that compiles the whole look bank out.

namespace fy::shader
{
    inline constexpr const char* SpriteVertex = R"(
#version 330 core

layout (location = 0) in vec2 position;
layout (location = 1) in vec2 uv;

layout (location = 2) in vec3 iPos;
layout (location = 3) in vec2 iSize;
layout (location = 4) in vec4 iUV;
layout (location = 5) in vec4 iFx;
layout (location = 6) in vec4 iTint;
layout (location = 7) in vec2 iLook;

uniform mat4 viewMatrix;
uniform mat4 projectionMatrix;
uniform float uLean;
uniform vec2 uTexel;

out vec2 vUv;
out vec4 vFx;
out vec4 vTint;
out float vFogDepth;
out vec4 vRect;
out vec2 vLocal;
out vec2 vLook;

void main()
{
    vec3 right = vec3(viewMatrix[0][0], viewMatrix[1][0], viewMatrix[2][0]);
    vec3 camUp = vec3(viewMatrix[0][1], viewMatrix[1][1], viewMatrix[2][1]);
    vec3 up = normalize(mix(vec3(0., 1., 0.), camUp, uLean));
    // iFx.w = squash (-1..1): positive = squash wide/short.
    float sq = iFx.w;
    vec2 size = iSize * vec2(1. + sq * 0.35, 1. - sq * 0.3);
    vec3 world = iPos + right * (position.x * size.x) + up * (position.y * size.y);
    vec4 mv = viewMatrix * vec4(world, 1.);
    // Nudge toward the camera so sprites do not clip into terrain slopes.
    mv.z += 0.25 + iSize.y * 0.05; // big sprites (bosses) need more, or uneven ground cuts their feet
    gl_Position = projectionMatrix * mv;
    vUv = vec2(mix(iUV.x, iUV.z, uv.x), mix(iUV.y, iUV.w, uv.y));
    vRect = vec4(min(iUV.x, iUV.z), min(iUV.y, iUV.w), max(iUV.x, iUV.z), max(iUV.y, iUV.w));
    vLocal = uv;
    vFx = iFx;
    vTint = iTint;
    vFogDepth = -mv.z;
    vLook = iLook;
}
)";

    inline constexpr const char* SpriteFragment = R"(
#version 330 core

in vec2 vUv;
in vec4 vFx;
in vec4 vTint;
in float vFogDepth;
in vec4 vRect;
in vec2 vLocal;
in vec2 vLook;

out vec4 fragColor;

uniform sampler2D map;
uniform vec2 uTexel;
uniform vec3 uFogColor;
uniform float uFogNear;
uniform float uFogFar;
uniform vec3 uLight;
uniform float uTime;
uniform sampler2D uLookPal;
uniform sampler2D uAux;
uniform float uPalRows;

float hash(vec2 p) { return fract(sin(dot(p, vec2(12.9898, 78.233))) * 43758.5453); }

vec3 hueShift(vec3 c, float a) { const vec3 k = vec3(0.57735); float ca = cos(a); return c * ca + cross(k, c) * sin(a) + k * dot(k, c) * (1. - ca); }

// Tinte variocolor (SHINY_TINT): a grey or pastel pixel keeps its luminance and shading but takes the species' hue, the coloured ones stay.
// Same recipe as shinyTintRgb (render/lookfx.ts) for the 2D views. c is sRGB, h in radians.
// The two-colour shiny (h above 6.2, SHINY_DUO): the yellows go turquoise and the oranges pink, keeping brightness; greys and blacks stay.
vec3 shinyDuo(vec3 c)
{
    float mx = max(c.r, max(c.g, c.b)), mn = min(c.r, min(c.g, c.b)), d = mx - mn;
    if (d / max(mx, 1e-6) < .18) return c;
    float s = mx == c.r ? mod((c.g - c.b) / d, 6.) : mx == c.g ? (c.b - c.r) / d + 2. : (c.r - c.g) / d + 4.;
    float k = s > 3.5 ? 0. : smoothstep(.55, .78, s);
    vec3 pink = clamp(abs(mod(5.45 + vec3(0., 4., 2.), 6.) - 3.) - 1., 0., 1.), teal = clamp(abs(mod(2.95 + vec3(0., 4., 2.), 6.) - 3.) - 1., 0., 1.);
    return mn + mix(pink, teal, k) * d;
}

vec3 shinyTint(vec3 c, float h)
{
    if (h > 6.2) return shinyDuo(c);
    float mx = max(c.r, max(c.g, c.b)), mn = min(c.r, min(c.g, c.b));
    float sat = (mx - mn) / max(mx, 1e-6);
    float w = 1. - smoothstep(.22, .5, sat);
    if (w <= 0.) return c;
    const vec3 lw = vec3(.299, .587, .114);
    float l = dot(c, lw);
    vec3 t = clamp(abs(mod(h * 0.95493 + vec3(0., 4., 2.), 6.) - 3.) - 1., 0., 1.);
    vec3 dT = t - dot(t, lw);
    float lp = l * (1. - .22 * smoothstep(.65, 1., l));
    float k = 1e9;
    for (int i = 0; i < 3; i++) { float d = dT[i]; if (d > 1e-6) k = min(k, (1. - lp) / d); else if (d < -1e-6) k = min(k, lp / -d); }
    vec3 o = clamp(lp + .6 * k * dT, 0., 1.);
    return mix(c, o, w);
}

float alphaAt(vec2 uv) { if (uv.x < vRect.x || uv.y < vRect.y || uv.x > vRect.z || uv.y > vRect.w) return 0.; return texture(map, uv).a; }

// Aspectos de Maestría (meta/looks.ts): the same per-pixel recipes as render/lookfx.ts (shadeLook, lookOutline), on sRGB values.
// vLook.x = style (LOOK_STYLE_INDEX, 0 = none), vLook.y = row of the palette texture (lookPalRow).
vec3 lkRamp(vec3 p0, vec3 p1, vec3 p2, vec3 p3, float l)
{
    float s = clamp(l, 0., 1.) * 3.;
    if (s < 1.) return mix(p0, p1, s);
    if (s < 2.) return mix(p1, p2, s - 1.);
    return mix(p2, p3, min(s - 2., 1.));
}

// The Tesoros' grand prizes (redone 2026-10-24): the same recipes as shadeEmber / shadeVerdant / shadeTidal / lookRim in render/lookfx.ts.
// ed = distance to the contour: 2 the outermost opaque pixel, 1 the ring behind it, 0 inside.
float vn(vec2 p)
{
    vec2 i = floor(p), f = p - i, u = f * f * (3. - 2. * f);
    return mix(mix(hash(i), hash(i + vec2(1., 0.)), u.x), mix(hash(i + vec2(0., 1.)), hash(i + vec2(1., 1.)), u.x), u.y);
}

float fr(float v) { return v - floor(v); }

#ifndef SAFE_LOOKS

vec3 lkEmber(float l, vec2 xy, float ed, vec3 p0, vec3 p1, vec3 p2, vec3 p3)
{
    float t = uTime;
    float lq = floor(l * 5. + .5) / 5.;
    vec3 o = lkRamp(p0, p1, p2, p3, lq * .62 + .04);
    if (lq > .75) o = mix(o, p2, .4);
    float n1 = vn(vec2(xy.x * .15 + 3.1, xy.y * .15)), n2 = vn(vec2(xy.x * .31 + 9.7, xy.y * .31 + t * .1));
    float d = abs(n1 + n2 * .35 - .675);
    float pl = .5 + .5 * sin(t * 3. - (xy.x + xy.y) * .09 + n2 * 5.);
    if (d < .03) o = pl > .7 ? p3 * 1.1 : p2 * 1.25;
    else if (d < .06) o = mix(o, p2, .55 * pl);
    float heat = vn(vec2(xy.x * .28, xy.y * .2 + t * 5.)) + .5 * vn(vec2(xy.x * .6 + 5., xy.y * .45 + t * 9.));
    float thr = ed > 1.5 ? .82 : ed > .5 ? 1.12 : 1.36;
    if (heat > thr + .35) o = p3 * 1.1; else if (heat > thr + .15) o = p2 * 1.2; else if (heat > thr) o = p1 * 1.3;
    if (hash(vec2(floor(xy.x / 2.), floor((xy.y + t * 26.) / 2.))) > .985 && l > .1) o = p3 * 1.1;
    return o;
}

vec3 lkVerdant(float l, vec2 xy, vec3 p0, vec3 p1, vec3 p2, vec3 p3)
{
    float t = uTime;
    float row = floor(xy.y / 5.);
    float px = (xy.x + mod(row, 2.) * 3.) / 6.;
    float cx = floor(px);
    float fx = px - cx, fy = (xy.y - row * 5. + .5) / 5.;
    float id = hash(vec2(cx, row));
    bool inLeaf = abs(fx - .5) * 2. + abs(fy - .5) * 2. < .95;
    float tq = floor(clamp(l * .95 + (id - .5) * .22, 0., 1.) * 5. + .5) / 5.;
    vec3 o;
    if (inLeaf) o = lkRamp(p0, p1, p2, p3, min(1., tq * .9 + .05 + (abs(fx - .5) < .09 ? .14 : 0.)));
    else o = lkRamp(p0, p1, p2, p3, l * .5);
    if (inLeaf && id > .4 && sin((xy.x * .5 - xy.y * .8) * .1 - t * .7) > .84) o = p3;
    float vx = xy.x + 4. * sin(xy.y * .14 + t * .8), vf = fr(vx / 18.), dv = abs(vf - .5) * 18.;
    if (dv < .6) o = mix(p1, p2, .5);
    else if (dv < 1.1) o = mix(o, p0, .7);
    else if (dv < 3. && mod(xy.y, 9.) < 2. && ((vf > .5) == (mod(floor(xy.y / 9.), 2.) < .5))) o = p2;
    float fcx = floor(xy.x / 11.), fcy = floor(xy.y / 11.), hh = hash(vec2(fcx + 7., fcy + 3.));
    if (hh > .8)
    {
        float ox = fcx * 11. + 3. + mod(floor(hh * 50.), 5.), oy = fcy * 11. + 3. + mod(floor(hh * 70.), 5.);
        float ph = .5 + .5 * sin(t * 1.1 + hh * 40.), dx = xy.x - ox, dy = xy.y - oy, md = abs(dx) + abs(dy);
        if (md < .5) o = ph > .2 ? vec3(1., .88, .3) : p3;
        else if (md <= ph * 3.3 && ph > .2) o = mod(abs(dx + dy), 2.) < .5 ? vec3(1., .7, .88) : vec3(1., .93, .97);
    }
    if (hash(vec2(floor(xy.x / 2.) + 11., floor((xy.y + t * 9.) / 2.))) > .985) o = mix(p3, vec3(1.), .5);
    return o;
}

vec3 lkTidal(float l, vec2 xy, float ed, vec3 p0, vec3 p1, vec3 p2, vec3 p3)
{
    float t = uTime, x = xy.x, y = xy.y;
    vec3 o = lkRamp(p0, p1, p2, p3, l * .7 + .12);
    o = mix(o, p1, clamp(y * .006, 0., 1.) * .25);
    float r1 = 1. - abs(2. * vn(vec2(x * .09 + t * .35, y * .09 + t * .2)) - 1.);
    float r2 = 1. - abs(2. * vn(vec2(x * .13 - t * .28 + 20., y * .13 + t * .22 + 7.)) - 1.);
    float cau = r1 * r2;
    if (cau > .72) o = mix(o, vec3(1.), .75); else if (cau > .55) o = mix(o, p3, .55);
    if (l > .35 && fr((x + y * .7) * .028 - t * .22) < .03) o = vec3(1.);
    float yw = y + 2. * sin(x * .22 + t * 2.2);
    if (fr(yw * .02 - t * .18) < .045) o = mix(o, p3, .65);
    float yy = floor(y + floor(t * 14.) + hash(vec2(floor(x / 7.), 7.)) * 40.);
    float bx = floor(x / 7.), by = floor(yy / 15.), hb = hash(vec2(bx + 2., by));
    if (hb > .86)
    {
        float dx = x - (bx * 7. + 3. + floor(sin(yy * .3 + hb * 6.) + .5)), dy = yy - (by * 15. + 7.), d = sqrt(dx * dx + dy * dy);
        if (abs(dx + 1.) < .5 && abs(dy + 1.) < .5) o = vec3(1.);
        else if (abs(d - 2.1) < .55) o = mix(o, vec3(1.), .8);
        else if (d < 1.6) o = mix(o, p3, .25);
    }
    float foam = vn(vec2(x * .35 + t * 1.2, y * .35 - t * .4));
    if (ed > 1.5) { if (foam > .4) o = vec3(1.); } else if (ed > .5 && foam > .62) o = mix(o, p3, .8);
    return o;
}

// The Aspectos Legendarios (2026-11-02): the same recipes as shadeAstral / shadePrism / shadeDivine / lookRim in render/lookfx.ts.
vec3 lkRainbow(float h) { return .6 + .4 * cos(6.2832 * (h + vec3(0., .33, .66))); }

float lkSeg(vec2 p, vec2 a, vec2 b) { vec2 v = b - a; float k = clamp(dot(p - a, v) / max(1e-6, dot(v, v)), 0., 1.); return length(p - a - v * k); }

vec2 lkStar(vec2 c) { return vec2(c.x * 12. + 2. + floor(hash(vec2(c.x, c.y + 31.)) * 8.), c.y * 12. + 2. + floor(hash(vec2(c.x + 17., c.y)) * 8.)); }

vec3 lkAstral(float l, vec2 xy, float ed, vec3 p0, vec3 p1, vec3 p2, vec3 p3)
{
    float t = uTime, x = xy.x, y = xy.y;
    vec3 o = lkRamp(p0, p1, p2, p3, floor((l * .6 + .04) * 6. + .5) / 6.);
    float n = vn(vec2(x * .07 + t * .15, y * .07 - t * .05)) + .5 * vn(vec2(x * .15 - t * .1 + 4., y * .15 + 2.));
    float k = clamp((n - .75) * 1.8, 0., 1.);
    if (k > 0.) o = mix(o, p2, floor(k * 3.) / 3. * .55);
    float s = hash(xy);
    if (s > .975) o = mix(o, p3, .5 + .5 * sin(t * 4. + s * 80.));
    vec2 cc = floor(xy / 12.);
    for (int j = 0; j < 4; j++)
    {
        vec2 a = cc - vec2(j == 0 || j == 2 ? 1. : 0., j < 2 ? 1. : 0.);
        vec2 sp = lkStar(a);
        if (fr(t * .2 + hash(a + vec2(3., 9.))) >= .55) continue;
        vec2 b1 = a + vec2(1., 0.), b2 = a + vec2(0., 1.);
        bool dot2 = mod(x + y, 2.) < .5;
        if (dot2 && hash(vec2(a.x * 3. + b1.x, a.y * 5. + b1.y)) >= .45 && lkSeg(xy, sp, lkStar(b1)) < .6) o = mix(o, p2, .7);
        if (dot2 && hash(vec2(a.x * 3. + b2.x, a.y * 5. + b2.y)) >= .6 && lkSeg(xy, sp, lkStar(b2)) < .6) o = mix(o, p2, .7);
        float d = abs(x - sp.x) + abs(y - sp.y);
        if (d < .5) o = vec3(1.);
        else if (d < 1.5 && (abs(x - sp.x) < .5 || abs(y - sp.y) < .5)) o = mix(p3, vec3(1.), .4);
    }
    float cyc = floor(t * .35), head = fr(t * .35) * 300. - 40., q0 = (hash(vec2(cyc, 3.)) - .5) * 80.;
    float df = head - (x + y);
    if (abs(x - y - q0) < .8 && df >= 0. && df < 16.) o = mix(o, vec3(1.), 1. - df / 16.);
    if (ed > 1.5) o = mix(o, p2, .45);
    return o;
}

vec3 lkPrism(float l, vec2 xy, float ed, vec3 p0, vec3 p1, vec3 p2, vec3 p3)
{
    float t = uTime, x = xy.x, y = xy.y;
    float u = (x + y) / 7., v = (x - y) / 7., fu = u - floor(u), fv = v - floor(v);
    float h = hash(vec2(floor(u) + 40., floor(v) + 40.));
    vec3 o = lkRamp(p0, p1, p2, p3, floor(clamp(l * .7 + .22 + (h - .5) * .4, 0., 1.) * 5. + .5) / 5.);
    if (fu < .12 || fv < .12) o = mix(o, p3, .45);
    float b = fr((x * .6 + y) * .012 - t * .3);
    if (b < .2) o = mix(o, lkRainbow(b / .2 + h * .3 + t * .1), .6);
    if (sin(t * 2. + h * 30.) > .96) o = mix(o, vec3(1.), .55);
    float gx = floor(x / 9.), gy = floor(y / 9.), hh = hash(vec2(gx + 5., gy + 11.));
    if (hh > .8)
    {
        float ph = .5 + .5 * sin(t * 3. + hh * 50.);
        if (ph > .6)
        {
            float dx = x - (gx * 9. + 4.), dy = y - (gy * 9. + 4.), r = ph > .88 ? 2. : 1.;
            if ((abs(dx) < .5 && abs(dy) <= r) || (abs(dy) < .5 && abs(dx) <= r)) o = vec3(1.);
        }
    }
    if (ed > 1.5) o = mix(o, lkRainbow((x + y) * .03 + t * .8), .5);
    return o;
}

vec3 lkDivine(float l, vec2 xy, float ed, vec3 p0, vec3 p1, vec3 p2, vec3 p3)
{
    float t = uTime, x = xy.x, y = xy.y;
    const vec3 gold = vec3(1., .82, .36), goldHi = vec3(1., .97, .78);
    vec3 o = lkRamp(p0, p1, p2, p3, floor((l * .78 + .12) * 6. + .5) / 6.);
    o = mix(o, p3, .18 * pow(.5 + .5 * sin(t * 2.2), 4.));
    float f = sin(x * .35 + sin(y * .2) * 2.2) * sin(y * .35 + sin(x * .2) * 2.2);
    if (abs(f) < .07 && l > .15) o = mix(o, fr((x - y) * .02 - t * .4) < .12 ? goldHi : gold, .7);
    float col = floor(x / 6.), yy = floor(y + t * 10. + hash(vec2(col, 4.)) * 40.), row = floor(yy / 12.), hb = hash(vec2(col + 9., row));
    if (hb > .84)
    {
        float dx = x - (col * 6. + 3.), dy = yy - (row * 12. + 6.);
        if (abs(dx) < .5 && abs(dy) < .5) o = vec3(1.);
        else if (abs(abs(dx) + abs(dy) - 1.) < .5) o = mix(o, goldHi, .8);
    }
    if (ed > 1.5) o = mix(o, goldHi, .75); else if (ed > .5) o = mix(o, gold, .35);
    return o;
}

// The second three Tesoros grand prizes (2026-11-07): the same recipes as shadePsionic / shadeSpectre / shadeStorm / lookRim in render/lookfx.ts.
bool lkIs(float a, float b) { return abs(a - b) < .5; }

vec3 lkPsionic(float l, vec2 xy, float ed, vec3 p0, vec3 p1, vec3 p2, vec3 p3)
{
    float t = uTime, x = xy.x, y = xy.y;
    float lq = floor(l * 5. + .5) / 5.;
    vec3 o = lkRamp(p0, p1, p2, p3, lq * .48 + .03);
    if (lq > .75) o = mix(o, p2, .22);
    float w = sin(x * .23 + t * 1.9) + sin(y * .29 - t * 1.4) + sin((x + y) * .16 + t * .8);
    float f = fr(w * .6 - t * .35);
    if (f < .07) o = mix(o, p2, .75); else if (f < .14) o = mix(o, p2, .3);
    float gx = floor(x / 7.), gy = floor(y / 7.), hh = hash(vec2(gx + 13., gy + 29.));
    if (hh > .74 && l > .08)
    {
        float ph = .5 + .5 * sin(t * 1.7 + hh * 40.);
        float dx = x - gx * 7. - 2., dy = y - gy * 7. - 2.;
        if (ph > .55 && dx > -.5 && dx < 2.5 && dy > -.5 && dy < 2.5)
        {
            float b = mod(floor(floor(hh * 4096.) / pow(2., floor(dy + .5) * 3. + floor(dx + .5))), 2.);
            if (b > .5 || (lkIs(dx, 1.) && lkIs(dy, 1.))) o = ph > .88 ? mix(p3, vec3(1.), .6) : p3;
        }
    }
    float beat = pow(.5 + .5 * sin(t * 2.6), 3.);
    if (ed > 1.5) o = mix(o, p2, .2 + .4 * beat);
    return o;
}

vec3 lkSpectre(float l, vec2 xy, float ed, vec3 p0, vec3 p1, vec3 p2, vec3 p3)
{
    float t = uTime, x = xy.x, y = xy.y;
    vec3 o = lkRamp(p0, p1, p2, p3, floor((l * .55 + .04) * 4. + .5) / 4.);
    float wq = vn(vec2(x * .2, y * .2 + t * .9));
    float g = vn(vec2(x * .11 + wq * 1.8, y * .11 + t * .7));
    if (g > .78) o = mix(o, p3, .45); else if (g > .64) o = mix(o, p2, .55);
    float heat = vn(vec2(x * .3, y * .22 + t * 4.)) + .5 * vn(vec2(x * .65 + 3., y * .5 + t * 7.));
    float thr = ed > 1.5 ? .8 : ed > .5 ? 1.1 : 1.4;
    if (heat > thr + .35) o = p3; else if (heat > thr + .15) o = mix(p2, vec3(1.), .2); else if (heat > thr) o = p2;
    float fx = floor(x / 13.), fy = floor(y / 12.), hf = hash(vec2(fx + 3., fy + 17.));
    if (hf > .8 && l < .7)
    {
        float ph = .5 + .5 * sin(t * .9 + hf * 60.);
        if (ph > .72)
        {
            float dx = x - fx * 13. - 2., dy = y - fy * 12. - 3.;
            bool eye = (lkIs(dy, 0.) && (lkIs(dx, 1.) || lkIs(dx, 2.) || lkIs(dx, 6.) || lkIs(dx, 7.))) || (lkIs(dy, 1.) && (lkIs(dx, 2.) || lkIs(dx, 6.)));
            bool grin = (lkIs(dy, 5.) && dx > .5 && dx < 7.5) || (lkIs(dy, 4.) && (lkIs(dx, 0.) || lkIs(dx, 8.)));
            if (eye || grin) o = ph > .86 ? mix(p3, vec3(1.), .5) : p3;
        }
    }
    return o;
}

vec3 lkStorm(float l, vec2 xy, float ed, vec3 p0, vec3 p1, vec3 p2, vec3 p3)
{
    float t = uTime, x = xy.x, y = xy.y;
    float lq = floor(l * 5. + .5) / 5.;
    vec3 o = mix(p0, mix(p1, vec3(1.), .32), lq);
    if (vn(vec2(x * .12 - t * .5, y * .16)) > .62) o = mix(o, mix(p1, vec3(1.), .45), .4);
    float k = floor(t * 3.);
    bool on = hash(vec2(k, 5.)) > .3;
    float n = vn(vec2(floor(x / 2.) * .32 + k * 7.31, floor(y / 2.) * .32 + k * 3.17)), d = abs(n - .5);
    if (on && d < .03) o = fr(t * 3.) < .5 ? vec3(1.) : p3; else if (on && d < .065) o = mix(o, p2, .7);
    if (hash(vec2(x, y + floor(t * 18.))) > .985) o = p2;
    o = mix(o, p2, .35 * pow(fr(t * .4), 6.));
    if (ed > 1.5 && vn(vec2(x * .5 + floor(t * 10.) * 3.7, y * .5)) > .5) o = mix(p2, vec3(1.), .4);
    return o;
}

// The Colección Estelar (2026-11-08, meta/starshop.ts): in step with shadeKintsugi / Sakura / Vitral / Abyss / Dawn in render/lookfx.ts.
vec3 lkKintsugi(float l, vec2 xy, float ed, vec3 p0, vec3 p1, vec3 p2, vec3 p3)
{
    float t = uTime, x = xy.x, y = xy.y;
    float lq = floor(l * 5. + .5) / 5.;
    vec3 o = mix(p0, p1, lq);
    if (lq > .75) o = mix(o, vec3(1.), .16);
    float d1 = abs(vn(vec2(x * .11 + 1.3, y * .11)) + .4 * vn(vec2(x * .27 + 7., y * .27 + 3.)) - .7);
    float d2 = abs(vn(vec2(x * .09 + 20., y * .14 + 9.)) - .5) * 1.2;
    float d = min(d1, d2), pl = fr((x * .7 + y) * .016 - t * .35), glow = .6 + .4 * sin(t * 2. + y * .1);
    if (d < .022) o = pl < .16 ? mix(p3, vec3(1.), .6) : p3; else if (d < .045) o = p2; else if (d < .07) o = mix(o, p2, .3 * glow);
    float s = hash(xy);
    if (s > .992) o = mix(o, p3, .5 + .5 * sin(t * 5. + s * 70.));
    if (ed > 1.5) o = mix(o, p2, .35);
    return o;
}

vec3 lkSakura(float l, vec2 xy, float ed, vec3 p0, vec3 p1, vec3 p2, vec3 p3)
{
    float t = uTime, x = xy.x, y = xy.y;
    vec3 o = lkRamp(p0, p1, p2, p3, floor((l * .5 + .5) * 5. + .5) / 5.);
    float sw = abs(sin(x * .22 + 2.2 * sin(y * .12 + t * .4)) + .6 * sin(y * .27 - x * .08 - t * .25));
    if (sw < .09) o = fr((x - y) * .02 - t * .3) < .15 ? p2 : mix(p1, vec3(.85, .12, .25), .6); else if (sw < .16) o = mix(o, p1, .35);
    float col = floor(x / 9.), yy = floor(y - t * 8. + hash(vec2(col, 2.)) * 30.), row = floor(yy / 13.), hp = hash(vec2(col + 5., row));
    if (hp > .72)
    {
        float dx = x - (col * 9. + 3. + floor(1.5 * sin(row + t) + .5)), dy = yy - (row * 13. + 5.), m = abs(dx) + abs(dy);
        if (m < .5) o = vec3(1.); else if (m < 1.5) o = p2;
    }
    if (ed > 1.5) o = mix(o, p2, .45);
    return o;
}

vec3 lkJewel(float k) { return k < 1. ? vec3(.92, .14, .3) : k < 2. ? vec3(.2, .42, 1.) : k < 3. ? vec3(.14, .8, .46) : k < 4. ? vec3(1., .7, .14) : vec3(.68, .28, .98); }

vec3 lkVitral(float l, vec2 xy, float ed, vec3 p0, vec3 p1, vec3 p2, vec3 p3)
{
    float t = uTime, x = xy.x, y = xy.y;
    float gx = floor(x / 6.), gy = floor(y / 6.), b1 = 1e9, b2 = 1e9, id = 0.;
    for (int j = -1; j <= 1; j++)
    {
        for (int i = -1; i <= 1; i++)
        {
            float cx = gx + float(i), cy = gy + float(j);
            float d = length(vec2(x - (cx * 6. + hash(vec2(cx, cy + 3.)) * 6.), y - (cy * 6. + hash(vec2(cx + 7., cy)) * 6.)));
            if (d < b1) { b2 = b1; b1 = d; id = hash(vec2(cx + 11., cy + 17.)); } else if (d < b2) b2 = d;
        }
    }
    float sweep = fr((x * .8 + y) * .012 - t * .22);
    if (l < .2) return fr((x - y) * .05 - t * .5) < .1 ? p2 : p0;
    float lq = floor(l * 6. + .5) / 6.;
    vec3 o = lkJewel(min(4., floor(id * 5.))) * (.36 + 1.02 * lq);
    if (lq > .8) o = mix(o, vec3(1.), .5 * (lq - .8) / .2 + .12);
    float beat = .5 + .5 * sin(t * 1.6 + id * 40.);
    o = mix(o, o * 1.35, beat * .6);
    if (b2 - b1 < .55) o = mix(o, p2, .75);
    if (sweep < .2) o = mix(o, vec3(1.), .55 * (1. - sweep / .2));
    if (ed > 1.5) o = mix(o, p2, .3);
    return o;
}

vec3 lkAbyss(float l, vec2 xy, float ed, vec3 p0, vec3 p1, vec3 p2, vec3 p3)
{
    float t = uTime, x = xy.x, y = xy.y;
    float lq = floor(l * 5. + .5) / 5.;
    vec3 o = l < .2 ? p0 : mix(p1, mix(p2, vec3(1.), .15), lq * lq * .9);
    float row = floor(y / 4.), px = (x + mod(row, 2.) * 3.) / 6., cx = floor(px), fx = px - cx, fy = (y - row * 4. + .5) / 4., id = hash(vec2(cx + 3., row + 11.));
    if (fy > .75 - abs(fx - .5) * .8) o *= .84;
    if (id > .5 && l >= .2)
    {
        float wv = pow(.5 + .5 * sin(x * .06 + y * .09 - t * 2.4 + id * 3.), 3.);
        float sq = length(vec2((fx - .5) * 6., (fy - .5) * 4.));
        if (sq < 1.05) { o = mix(o, id > .86 ? p3 : p2, .25 + .75 * wv); if (sq < .5 && wv > .8) o = vec3(1.); }
    }
    if (fr(y * .012 - t * .12) < .06) o = mix(o, p2, .18);
    if (hash(vec2(x, y + floor(t * 3.))) > .99) o = p2;
    if (ed > 1.5) o = mix(o, p2, .25 + .35 * pow(.5 + .5 * sin(t * 2.4), 3.));
    return o;
}

vec3 lkDawn(float l, vec2 xy, float ed, vec3 p0, vec3 p1, vec3 p2, vec3 p3)
{
    float t = uTime, x = xy.x, y = xy.y;
    vec3 o = lkRamp(p0, p1, p2, p3, floor(clamp(l * 1.05 + .08 - y * .004, 0., 1.) * 6. + .5) / 6.);
    float n = vn(vec2(x * .12 - t * .4, y * .2)) + .5 * vn(vec2(x * .27 - t * .7 + 3., y * .4));
    if (n > .98) o = mix(o, p3, .75); else if (n > .85) o = mix(o, p2, .4);
    if (fr((x - y * .6) * .02 - t * .3) < .07) o = mix(o, vec3(1.), .7);
    if (ed > 1.5) o = mix(o, p2, .6); else if (ed > .5) o = mix(o, p2, .2);
    return o;
}

// The rim on the transparent pixel touching the sprite; a = 0 leaves it empty.
vec4 lkRim(float st, vec2 xy, vec3 p1, vec3 p2, vec3 p3)
{
    float t = uTime, x = xy.x, y = xy.y;
    if (st < 13.5)
    {
        float h = vn(vec2(x * .3, y * .25 + t * 6.)) + .5 * vn(vec2(x * .7 + 2., y * .5 + t * 10.));
        if (h < .5) return vec4(0.);
        return vec4(h > 1. ? p3 * 1.1 : h > .75 ? p2 * 1.2 : p1 * 1.5, 1.);
    }
    else if (st < 14.5)
    {
        if (mod(x + y, 3.) < .5) return vec4(0.);
        if (hash(xy) > .93) return vec4(mix(p3, vec3(1.), .4), 1.);
        return vec4(mod(floor(x / 2.) + floor(y / 2.), 2.) < .5 ? p2 : mix(p2, p3, .5), 1.);
    }
    if (st < 15.5)
    {
        float n = vn(vec2(x * .4 + t * 1.6, y * .4));
        if (n < .22) return vec4(0.);
        return vec4(n > .38 ? vec3(1.) : p3, 1.);
    }
    if (st < 16.5)
    {
        if (hash(vec2(x, y + floor(t * 6.))) > .9) return vec4(1.);
        float n = vn(vec2(x * .5 + t * 2., y * .5));
        return n > .62 ? vec4(1.) : n > .4 ? vec4(p2, 1.) : vec4(0.);
    }
    if (st < 17.5)
    {
        if (mod(x + y + floor(t * 8.), 4.) < .5) return vec4(0.);
        return vec4(lkRainbow((x + y) * .03 + t * .8), 1.);
    }
    if (st < 18.5)
    {
        if (mod(x * 3. + y * 7. + floor(t * 6.), 5.) < .5) return vec4(0.);
        return vec4(sin(x * .7 - y * .4 + t * 5.) > 0. ? vec3(1., .97, .78) : vec3(1., .82, .36), 1.);
    }
    if (st < 19.5)
    {
        if (hash(vec2(x, y + floor(t * 5.))) > .93) return vec4(1.);
        float n = fr((x - y) * .125 + t * 1.5);
        return n < .3 ? vec4(0.) : vec4(n > .7 ? p3 : p2, 1.);
    }
    if (st < 20.5)
    {
        float h = vn(vec2(x * .35, y * .3 + t * 5.));
        return h < .45 ? vec4(0.) : vec4(h > .72 ? p3 : p2, 1.);
    }
    if (st < 21.5)
    {
        float n = vn(vec2(x * .5 + floor(t * 10.) * 3.7, y * .5));
        return n < .45 ? vec4(0.) : vec4(n > .62 ? vec3(1.) : p2, 1.);
    }
    if (st < 22.5) { float n = vn(vec2(x * .5 + t * .8, y * .5)); return n < .5 ? vec4(0.) : vec4(n > .66 ? p3 : p2, 1.); }
    if (st < 23.5) { float n = vn(vec2(x * .45 + t * .5, y * .45 - t * .9)); return n < .42 ? vec4(0.) : vec4(n > .62 ? p3 : p2, 1.); }
    if (st < 24.5) { if (hash(vec2(x, y + floor(t * 4.))) > .9) return vec4(1.); return vec4(fr((x + y) * .1 - t * .8) < .2 ? lkJewel(floor(fr((x + y) * .025) * 5.)) : p2, 1.); }
    if (st < 25.5) { float n = fr((x + y) * .14 - t * 1.2); if (n < .5) return vec4(0.); return vec4(hash(xy) > .9 ? p3 : p2, 1.); }
    if (st < 26.5)
    {
        float n = vn(vec2(x * .35 + t * .4, y * .35 - t * 1.8));
        return n < .4 ? vec4(0.) : vec4(n > .6 ? p3 : p2, 1.);
    }
    // Relieve (Míticos): a closed thread of gold with a glint that runs along it (p2, p3 are the wire's ramp).
    if (st < 27.5) { float n = fr((x + y) * .045 - t * .6); return vec4(n < .14 ? vec3(1.) : n < .45 ? p3 : p2, 1.); }
    // Vanguardia: foam and indigo, flickering data, marigold petals and a neon sign.
    if (st < 28.5) return vec4(hash(vec2(floor((x + floor(t * 4.)) / 2.), floor(y / 2.))) > .4 ? p3 : p1, 1.);
    if (st < 29.5) { float h = hash(vec2(floor(y / 2.) + .5, floor(t * 10.))); return h < .45 ? vec4(0.) : vec4(h > .8 ? p3 : p2, 1.); }
    if (st < 30.5) { float n = hash(vec2(floor((x + y + floor(t * 3.)) / 2.), 1.5)); return n > .75 ? vec4(0.) : vec4(n > .4 ? p2 : vec3(1., .48, .1), 1.); }
    if (st < 31.5)
    {
        if (hash(vec2(floor(t * 12.), 3.)) > .93) return vec4(0.);
        return vec4(fr(y * .12 - t * 1.2) < .5 ? p1 : p3, 1.);
    }
    // The third six Tesoros grand prizes (2026-11-21): crystal shards, frosting, icicles, thorny filigree, an energy dash and slime.
    if (st < 32.5)
    {
        if (hash(floor(xy / 2.)) < .4) return vec4(0.);
        if (hash(vec2(x, y + floor(t * 3.))) > .9) return vec4(1.);
        return vec4(hash(vec2(x + 7., y)) > .5 ? p2 : p3, 1.);
    }
    if (st < 33.5)
    {
        if (mod(x + y + floor(t * 2.), 5.) < .5) return vec4(0.);
        float h = hash(floor(xy / 2.));
        return vec4(h > .85 ? p1 : h > .72 ? p2 : p3, 1.);
    }
    if (st < 34.5)
    {
        if (hash(vec2(x, y + floor(t * 3.))) > .94) return vec4(1.);
        if (hash(vec2(floor(x / 2.), 7.)) > .45) return vec4(hash(xy) > .5 ? p3 : p2, 1.);
        return mod(y, 2.) < .5 ? vec4(p2, 1.) : vec4(0.);
    }
    if (st < 35.5)
    {
        float n = vn(vec2(x * .6 + floor(t * 4.) * 1.3, y * .6));
        return n < .42 ? vec4(0.) : vec4(n > .66 ? p3 : mod(x + y, 3.) < .5 ? p1 : p2, 1.);
    }
    if (st < 36.5)
    {
        float n = fr((x + y) * .125 - t * 2.);
        return n < .35 ? vec4(0.) : vec4(n > .85 ? vec3(1.) : mod(floor((x + y) / 8.), 2.) < .5 ? p3 : p2, 1.);
    }
    float n = vn(vec2(x * .4, y * .3 - t * 1.5));
    return n < .45 ? vec4(0.) : vec4(n > .68 ? p3 : p2, 1.);
}

// Vanguardia (meta/starshop.ts VANGUARD): the same recipes as shadeUkiyo / shadeGlitch / shadeCalavera / shadeSynth in render/lookfx.ts.
vec3 lkUkiyo(float l, vec2 xy, float ed, vec3 p0, vec3 p1, vec3 p2, vec3 p3)
{
    float t = uTime, x = xy.x, y = xy.y;
    float k = l < .26 ? 0. : l < .56 ? 1. : l < .8 ? 2. : 3.;
    vec3 o = k < .5 ? p0 : k < 1.5 ? p1 : k < 2.5 ? p2 : p3;
    float wy = floor(y + 2. * sin(x * .35 + t * 1.2));
    if (k > .5 && k < 2.5 && mod(wy, 7.) < .5) o = k < 1.5 ? p2 : p3;
    if (ed > 1.5 && k > .5 && hash(vec2(floor(x / 2.) + floor(t * 2.), floor(y / 2.))) > .55) o = p3;
    return o;
}

vec3 lkGlitch(vec3 c, vec2 xy, vec3 p0, vec3 p1, vec3 p2, vec3 p3)
{
    float t = uTime, x = xy.x, y = xy.y;
    float tick = floor(t * 8.), bandY = floor(y / 3.);
    float dx = hash(vec2(bandY + 1.3, tick)) > .84 ? floor((hash(vec2(bandY, tick + 7.)) - .5) * 10. + .5) : 0.;
    vec2 u0 = vUv + vec2(dx * uTexel.x, 0.);
    vec3 s0 = alphaAt(u0) > .5 ? texture(map, u0).rgb : c;
    vec2 ur = u0 - vec2(uTexel.x, 0.), ub = u0 + vec2(uTexel.x, 0.);
    vec3 o = vec3(alphaAt(ur) > .5 ? texture(map, ur).r : s0.r, s0.g, alphaAt(ub) > .5 ? texture(map, ub).b : s0.b);
    float l2 = clamp((dot(o, vec3(.299, .587, .114)) - .08) / .84, 0., 1.);
    o = mix(o, lkRamp(p0, p1, p2, p3, l2), .45);
    if (abs(dx) > .5) o = mix(o, dx > 0. ? p3 : p2, .3);
    if (mod(y, 2.) < .5) o *= .86;
    float hs = hash(vec2(floor(x / 4.) + 9.1, floor(y / 4.) + floor(t * 5.) * 1.7));
    if (hs > .94) o = hash(vec2(x + tick, y)) > .5 ? p3 : p0;
    return o;
}

vec3 lkCalavera(float l, vec2 xy, float ed, vec3 p0, vec3 p1, vec3 p2, vec3 p3)
{
    float t = uTime, x = xy.x, y = xy.y;
    vec3 bone = l < .2 ? p0 : l < .4 ? mix(p1, p3, .45) : l < .72 ? p3 * .9 : p3;
    vec3 o = bone;
    if (l >= .4)
    {
        float fx = floor(x / 7.), fy = floor(y / 7.), hh = hash(vec2(fx + 3., fy + 7.));
        if (hh > .3)
        {
            float ox = fx * 7. + 2. + mod(floor(hh * 50.), 3.), oy = fy * 7. + 2. + mod(floor(hh * 70.), 3.);
            float dx = abs(x - ox), dy = abs(y - oy), md = dx + dy;
            bool on = sin(t * 2. + hh * 40.) > 0.;
            float k = mod(floor(hh * 400.), 4.);
            vec3 col = k < .5 ? p1 : k < 1.5 ? p2 : k < 2.5 ? vec3(.24, .84, .82) : vec3(.66, .42, 1.);
            if (md < .5) o = on ? vec3(1.) : p2;
            else if (md < 1.5) o = col;
            else if (md < 2.5 && abs(dx - 1.) < .5) o = mix(col, bone, on ? .2 : .55);
        }
    }
    if (ed > 1.5 && l >= .2) o = mod(x + y, 4.) < 2. ? p1 : p2;
    return o;
}

vec3 lkSynth(float l, vec2 xy, float ed, vec3 p0, vec3 p1, vec3 p2, vec3 p3)
{
    float t = uTime, x = xy.x, y = xy.y;
    vec3 o = l < .2 ? p0 : l < .38 ? mix(p0, p1, .55) : l < .56 ? p1 : l < .74 ? mix(p1, p2, .6) : l < .9 ? p2 : vec3(1., .96, .7);
    if (l >= .56 && fr((y - t * 4.) / 5.) < .2) o = mix(o, p0, .55);
    if (l >= .2 && l < .38 && fr((x + y * .5 + t * 3.) / 8.) < .125) o = mix(o, p3, .6);
    if (l > .5 && fr((x + y) * .03 - t * .4) < .05) o = mix(p3, vec3(1.), .6);
    if (ed > 1.5 && l >= .2) o = mix(o, p3, .6);
    return o;
}

// The third six Tesoros grand prizes (2026-11-21): the same recipes as shadeGeode / Candy / Frost / Gothic / Circuit / Toxic and lookRim in render/lookfx.ts.
vec3 lkGeode(float l, vec2 xy, float ed, vec3 p0, vec3 p1, vec3 p2, vec3 p3)
{
    float t = uTime, x = xy.x, y = xy.y;
    if (l < .15) return p0;
    float lq = floor(l * 4. + .5) / 4.;
    vec3 o = mix(vec3(.1, .12, .11), vec3(.44, .49, .45), lq);
    float gx = floor(x / 9.), gy = floor(y / 9.), b1 = 1e9, b2 = 1e9, id = 0.;
    vec2 sp = vec2(0.);
    for (int j = -1; j <= 1; j++)
    {
        for (int i = -1; i <= 1; i++)
        {
            float cx = gx + float(i), cy = gy + float(j);
            vec2 pp = vec2(cx * 9. + 1. + hash(vec2(cx, cy + 5.)) * 7., cy * 9. + 1. + hash(vec2(cx + 3., cy)) * 7.);
            float d = length(xy - pp);
            if (d < b1) { b2 = b1; b1 = d; id = hash(vec2(cx + 9., cy + 13.)); sp = pp; } else if (d < b2) b2 = d;
        }
    }
    float edge = b2 - b1;
    float k = .5 + .5 * sin(t * .55 + id * 37.);
    float open = clamp((k - .28) * 10., 0., 7.);
    float glow = .5 + .5 * sin(t * 2. + id * 20.);
    if (edge < open + .9)
    {
        if (edge < .9) o = mix(p1, p2, glow);
        else if (edge < 1.9) o = p1;
        else if (edge < 2.8) o = mix(p2, p3, .25);
        else if (edge < 3.6) o = p3;
        else
        {
            float f = mod(floor((atan(y - sp.y, x - sp.x) + 3.1416) * .955 + id * 6.), 3.);
            o = f < .5 ? p2 : f < 1.5 ? mix(p2, p3, .45) : mix(p1, p2, .6);
            if (hash(vec2(x, y + floor(t * 4.))) > .975) o = vec3(1.);
        }
        o = mix(o, o * .6, (1. - lq) * .45);
    }
    else if (edge < 1.3) o = mix(o, p2, .35 + .25 * glow);
    if (ed > 1.5) o = mix(o, p2, .3);
    return o;
}

vec3 lkSprinkle(float k) { return k < .5 ? vec3(1., .48, .72) : k < 1.5 ? vec3(.54, .94, .82) : k < 2.5 ? vec3(1., .86, .3) : k < 3.5 ? vec3(.72, .56, 1.) : vec3(1.); }

vec3 lkCandy(float l, vec2 xy, float ed, vec3 p0, vec3 p1, vec3 p2, vec3 p3)
{
    float t = uTime, x = xy.x, y = xy.y;
    if (l < .16) return p0;
    float lq = floor(l * 4. + .5) / 4.;
    float s = (x + y) * .12 + 1.2 * sin(y * .12 + t * .8) - t * .6;
    float b = floor(fr(s) * 3.);
    vec3 o = b < .5 ? p1 : b < 1.5 ? p3 : p2;
    o = mix(o, p0, (1. - lq) * .5);
    if (lq > .7) o = mix(o, vec3(1.), .15);
    if (fr((x - y * .5) * .025 - t * .35) < .06) o = mix(o, vec3(1.), .7);
    float cx = floor(x / 5.), cy = floor(y / 5.), h = hash(vec2(cx + 1., cy + 2.));
    if (h > .68 && sin(t * 1.5 + h * 50.) > -.3)
    {
        float dx = x - cx * 5. - 1., dy = y - cy * 5. - 2.;
        bool hit = h > .84 ? (dx > -.5 && dx < .5 && dy > -.5 && dy < 1.5) : (dx > -.5 && dx < 1.5 && dy > -.5 && dy < .5);
        if (hit) o = lkSprinkle(mod(floor(h * 997.), 5.));
    }
    if (ed > 1.5) o = mix(o, p3, .55);
    return o;
}

vec3 lkFrost(float l, vec2 xy, float ed, vec3 p0, vec3 p1, vec3 p2, vec3 p3)
{
    float t = uTime, x = xy.x, y = xy.y;
    float lq = floor(l * 4. + .5) / 4.;
    vec3 o = lkRamp(p0, p1, p2, p3, lq * .55 + .02);
    if (abs(vn(vec2(x * .1, y * .1)) - .5) < .02) o = mix(o, p2, .4);
    float g = vn(vec2(x * .06 + 3., y * .06)) - (ed > 1.5 ? .3 : ed > .5 ? .15 : 0.);
    float cover = .42 + .32 * sin(t * .45);
    if (g < cover)
    {
        float r = 1. - abs(2. * vn(vec2(x * .17 + 7., y * .17 + 1.)) - 1.);
        if (r > .9) o = p3;
        else if (r > .64 && mod(x + y, 4.) < .5) o = mix(o, p3, .75);
        else if (r > .64 && mod(x - y + 400., 4.) < .5) o = mix(o, p2, .6);
        if (cover - g < .03) o = mix(p2, vec3(1.), .5);
    }
    if (hash(vec2(x, y + floor(t * 2.))) > .99) o = vec3(1.);
    if (ed > 1.5) o = mix(o, p3, .45);
    return o;
}

vec3 lkGothic(float l, vec2 xy, float ed, vec3 p0, vec3 p1, vec3 p2, vec3 p3)
{
    float t = uTime, x = xy.x, y = xy.y;
    float lq = floor(l * 4. + .5) / 4.;
    vec3 o = lkRamp(p0, p1, p2, p3, lq * .26 + .02);
    if (fr(x * .03 + sin(y * .05) * .3 - t * .1) < .1) o = mix(o, p2, .25);
    if (l >= .15)
    {
        float u = mod(x, 8.) - 4., v = mod(y, 11.), au = abs(u);
        bool arch = v < 5.5 ? abs(length(vec2(au + 2., v - 5.)) - 6.) < .6 : au > 3.5;
        bool ring = lkIs(abs(u) + abs(v - 7.), 1.);
        if (arch || ring)
        {
            float w = .5 + .5 * sin(x * .05 + y * .09 - t * 1.2);
            o = w > .85 ? mix(p2, p3, .4) : mix(p1 * 1.3, p2, w);
        }
    }
    o = mix(o, p2, .1 * clamp(1. - y * .02, 0., 1.));
    float row = floor(y / 14.);
    if (hash(vec2(row, 9.)) > .4)
    {
        float bx = floor(fr(t * .12 + hash(vec2(row, 3.))) * 96.) - 16., dx = x - bx, dy = y - (row * 14. + 5.);
        if (dx > -.5 && dx < 4.5 && dy > -.5 && dy < 2.5)
        {
            bool up = mod(floor(t * 6.), 2.) < .5;
            bool on = up ? (dy < .5 ? (dx < .5 || dx > 3.5) : dy < 1.5 ? true : (lkIs(dx, 1.) || lkIs(dx, 3.)))
                : (dy < .5 ? lkIs(dx, 2.) : dy < 1.5 ? true : (dx < .5 || dx > 3.5));
            if (on) o = p0;
        }
    }
    if (ed > 1.5) o = mix(o, p2, .35);
    return o;
}

vec3 lkCircuit(float l, vec2 xy, float ed, vec3 p0, vec3 p1, vec3 p2, vec3 p3)
{
    float t = uTime, x = xy.x, y = xy.y;
    if (l < .15) return p0;
    float lq = floor(l * 4. + .5) / 4.;
    vec3 o = mix(p0, mix(p1, vec3(1.), .15), lq);
    float cx = floor(x / 6.), cy = floor(y / 6.), lx = x - cx * 6., ly = y - cy * 6., h = hash(vec2(cx + 4., cy + 8.));
    bool hz = ly < .5 && hash(vec2(cx, cy + 21.)) > .35;
    bool vt = lkIs(lx, 3.) && hash(vec2(cx + 17., cy)) > .4;
    bool dg = h > .8 && abs(lx - ly) < .5;
    float charge = pow(fr(t * .33), 8.);
    if (h > .93)
    {
        if (lx > .5 && lx < 4.5 && ly > .5 && ly < 4.5) o = ((lx < 1.5 || lx > 3.5) && mod(y, 2.) < .5) ? p2 : mix(p0, p1, .4);
    }
    else if (hz || vt || dg)
    {
        o = mix(mix(p2, p1, .4), p2, lq * .6 + charge * .4);
        float p = fr((x + y) * .05 - t * .9 + h);
        if (p < .03) o = vec3(1.); else if (p < .09) o = p3;
    }
    if (lx < 1.5 && ly < 1.5 && hash(vec2(cx + 2., cy + 30.)) > .7) o = mix(p2, vec3(1.), .3);
    if (abs(y - fr(t * .3) * 80.) < 1.) o = mix(o, p3, .5);
    if (ed > 1.5) o = mix(o, p3, .35);
    return o;
}

vec3 lkToxic(float l, vec2 xy, float ed, vec3 p0, vec3 p1, vec3 p2, vec3 p3)
{
    float t = uTime, x = xy.x, y = xy.y;
    float lq = floor(l * 5. + .5) / 5.;
    vec3 o = mix(p0, p1, lq);
    if (lq > .75) o = mix(o, vec3(.6, .4, .8), .35);
    float r = 1. - abs(2. * vn(vec2(x * .16 + t * .05, y * .16)) - 1.), pu = .5 + .5 * sin(t * 2.5 - (x + y) * .06);
    if (r > .95) o = mix(p2, p3, pu * .6); else if (r > .88) o = mix(o, p2, .5 * pu + .2);
    float bx = floor(x / 8.), by = floor(y / 8.), hb = hash(vec2(bx + 6., by + 2.));
    if (hb > .74 && l >= .15)
    {
        float ph = fr(t * .5 + hb * 7.), d = length(vec2(x - bx * 8. - 4., y - by * 8. - 4.));
        if (abs(d - ph * 3.2) < .6) o = ph > .88 ? p3 : p2;
    }
    float col = floor(x / 5.), hd = hash(vec2(col, 4.));
    if (hd > .6 && lkIs(x - col * 5., 2.))
    {
        float yd = fr(t * .25 + hd * 3.) * 70.;
        if (y < yd && y >= yd - 1.) o = p3; else if (y < yd && y > yd - 6.) o = p2;
    }
    if (ed > 1.5) o = mix(o, p2, .25);
    return o;
}

// Aspectos Míticos (meta/mythic.ts): the relief baked in Blender (uAux: R, G = normal, B = region · tone · occlusion), lit live by a light
// that swings over the piece. Five materials, each with its own ramp in consecutive rows of the palette texture (wire, body, inlay,
// metal, light). The same recipe as shadeRelief in render/lookfx.ts.
vec3 lkPalAt(float i, float r) { return texture(uLookPal, vec2((i + .5) / 4., (vLook.y + r + .5) / uPalRows)).rgb; }
vec3 lkRampAt(float r, float l) { return lkRamp(lkPalAt(0., r), lkPalAt(1., r), lkPalAt(2., r), lkPalAt(3., r), l); }

vec3 lkRelief(vec2 xy, float ed)
{
    float t = uTime;
    vec3 ax = texture(uAux, vUv).rgb;
    float bb = floor(ax.b * 255. + .5);
    float reg = floor(bb / 32.), tone = floor(mod(bb, 32.) / 8.), ao = mod(bb, 8.) / 7.;
    vec2 nx = ax.rg * 2. - 1.;
    vec3 n = vec3(nx, sqrt(max(0., 1. - dot(nx, nx))));
    float a = t * 1.05;
    vec3 L = normalize(vec3(cos(a) * .66, .52 + .2 * sin(a * .5), .6));
    float d = max(0., dot(n, L));
    float sp = pow(max(0., dot(n, normalize(L + vec3(0., 0., 1.)))), 20.);
    float v = (.2 + d * .62 + (tone - 1.) * .14) * (.6 + .4 * ao);
    v = floor(clamp(v, 0., 1.) * 8. + .5) / 8.;
    vec3 o;
    if (reg < .5) { o = lkRampAt(0., v * .78 + .06); if (sp > .5) o = lkPalAt(3., 0.); }
    else if (reg < 1.5)
    {
        o = lkRampAt(1., v * .95);
        if (sp > .45) o = mix(o, lkPalAt(3., 1.), .9);
        float fl = hash(xy + 3.7);
        if (fl > .95 && sin(t * 2.5 + fl * 90.) > .1) o = lkPalAt(2., 3.);
    }
    else if (reg < 2.5)
    {
        o = lkRampAt(2., v * .78 + .2 + .07 * sin(t * 2.2 + xy.y * .3));
        if (sp > .45) o = mix(o, vec3(1.), .75);
    }
    else if (reg < 3.5)
    {
        float m = v * v * (3. - 2. * v);
        o = lkRampAt(3., m * .78 + .22 * (.5 + .5 * sin(n.x * 5. + n.y * 3. + a * 2.)));
        if (sp > .35) o = mix(o, vec3(1.), .85);
    }
    else { o = mix(lkPalAt(2., 4.), lkPalAt(3., 4.), .5 + .5 * sin(t * 4.)); }
    // The sun's pulse: a line of golden light that climbs the body every few seconds.
    float py = 70. - fr(t * .2) * 110.;
    if (abs(xy.y - py) < 1. && reg > .5 && reg < 3.5) o = mix(o, lkPalAt(3., 3.), .55);
    if (ed > 1.5 && reg > .5) o = mix(o, lkPalAt(3., 2.), .22);
    return o;
}

vec3 lookColor(float st, vec3 c, vec2 xy, float ed, vec3 p0, vec3 p1, vec3 p2, vec3 p3)
{
    float l = clamp((dot(c, vec3(.299, .587, .114)) - .08) / .84, 0., 1.);
    float t = uTime;
    vec3 o;
    if (st < 1.5) { o = l < .25 ? p0 : l < .5 ? p1 : l < .75 ? p2 : p3; }
    else if (st < 2.5)
    {
        o = lkRamp(p0, p1, p2, p3, l * .85);
        float crack = hash(floor(xy / 2.));
        float pulse = .75 + .25 * sin(t * 3. + xy.y * .25);
        if (l > .62) o = mix(o, p3 * 1.25, (l - .62) * 2.2 * pulse);
        if (crack > .94) o = p2 * 1.5 * pulse;
    }
    else if (st < 3.5)
    {
        o = lkRamp(p0, p1, p2, p3, l * .6 + .4);
        if (fract((xy.x + xy.y) * .035 - t * .45) < .07) o = mix(o, vec3(1.), .7);
        float s = hash(xy);
        if (s > .985) o = mix(o, vec3(1.), .5 + .5 * sin(t * 5. + s * 40.));
    }
    else if (st < 4.5)
    {
        o = lkRamp(p0, p1, p2, p3, pow(l, .9));
        if (fract((xy.x - xy.y * .5) * .028 - t * .35) < .09) o = mix(o, p3, .85);
    }
    else if (st < 5.5)
    {
        float h = l * 1.4 + (xy.x + xy.y) * .012 + t * .3;
        vec3 rb = .6 + .4 * cos(6.2832 * (h + vec3(0., .33, .66)));
        o = mix(lkRamp(p0, p1, p2, p3, l), rb, .5);
        if (mod(xy.y, 3.) < .5) o *= .86;
    }
    else if (st < 6.5) { o = lkRamp(p0, p1, p2, p3, l * .62); }
    else if (st < 7.5)
    {
        o = lkRamp(p0, p1, p2, p3, l * .72);
        o = mix(o, p2, .18 * (.5 + .5 * sin(xy.x * .06 + xy.y * .04 + t * .4)));
        float s = hash(xy);
        if (s > .972) o = mix(o, vec3(1.), .55 + .45 * sin(t * 4. + s * 60.));
    }
    else if (st < 8.5) { o = l < .33 ? p0 : l < .68 ? p1 : p2; }
    else if (st < 9.5) { o = lkRamp(p0, p1, p2, p3, l) * (.84 + .16 * hash(xy)); }
    else if (st < 10.5) { o = l < .28 ? p0 : l < .55 ? p1 : p2; }
    else if (st < 11.5)
    {
        o = lkRamp(p0, p1, p2, p3, l);
        float f = .5 + .5 * sin(xy.y * .45 + t * 9. + xy.x * .21);
        o = mix(o, p3, .22 * f * l);
    }
    else if (st < 12.5)
    {
        o = lkRamp(p0, p1, p2, p3, l * .8);
        float k = max(0., sin(xy.y * .12 - t * 1.5 + sin(xy.x * .08) * 2.));
        o = mix(o, p2, .55 * k * k * k);
    }
    else if (st < 13.5) { o = lkEmber(l, xy, ed, p0, p1, p2, p3); }
    else if (st < 14.5) { o = lkVerdant(l, xy, p0, p1, p2, p3); }
    else if (st < 15.5) { o = lkTidal(l, xy, ed, p0, p1, p2, p3); }
    else if (st < 16.5) { o = lkAstral(l, xy, ed, p0, p1, p2, p3); }
    else if (st < 17.5) { o = lkPrism(l, xy, ed, p0, p1, p2, p3); }
    else if (st < 18.5) { o = lkDivine(l, xy, ed, p0, p1, p2, p3); }
    else if (st < 19.5) { o = lkPsionic(l, xy, ed, p0, p1, p2, p3); }
    else if (st < 20.5) { o = lkSpectre(l, xy, ed, p0, p1, p2, p3); }
    else if (st < 21.5) { o = lkStorm(l, xy, ed, p0, p1, p2, p3); }
    else if (st < 22.5) { o = lkKintsugi(l, xy, ed, p0, p1, p2, p3); }
    else if (st < 23.5) { o = lkSakura(l, xy, ed, p0, p1, p2, p3); }
    else if (st < 24.5) { o = lkVitral(l, xy, ed, p0, p1, p2, p3); }
    else if (st < 25.5) { o = lkAbyss(l, xy, ed, p0, p1, p2, p3); }
    else if (st < 26.5) { o = lkDawn(l, xy, ed, p0, p1, p2, p3); }
    else if (st < 27.5) { o = lkRelief(xy, ed); }
    else if (st < 28.5) { o = lkUkiyo(l, xy, ed, p0, p1, p2, p3); }
    else if (st < 29.5) { o = lkGlitch(c, xy, p0, p1, p2, p3); }
    else if (st < 30.5) { o = lkCalavera(l, xy, ed, p0, p1, p2, p3); }
    else if (st < 31.5) { o = lkSynth(l, xy, ed, p0, p1, p2, p3); }
    else if (st < 32.5) { o = lkGeode(l, xy, ed, p0, p1, p2, p3); }
    else if (st < 33.5) { o = lkCandy(l, xy, ed, p0, p1, p2, p3); }
    else if (st < 34.5) { o = lkFrost(l, xy, ed, p0, p1, p2, p3); }
    else if (st < 35.5) { o = lkGothic(l, xy, ed, p0, p1, p2, p3); }
    else if (st < 36.5) { o = lkCircuit(l, xy, ed, p0, p1, p2, p3); }
    else { o = lkToxic(l, xy, ed, p0, p1, p2, p3); }
    return clamp(o, 0., 1.);
}

#else

vec3 lookColor(float st, vec3 c, vec2 xy, float ed, vec3 p0, vec3 p1, vec3 p2, vec3 p3) { return c; }
vec4 lkRim(float st, vec2 xy, vec3 p1, vec3 p2, vec3 p3) { return vec4(0.); }

#endif

vec3 srgbToLin(vec3 c) { return pow(c, vec3(2.2)); }
vec3 linToSrgb(vec3 c) { return pow(c, vec3(1. / 2.2)); }

vec3 lookPal(float i) { return texture(uLookPal, vec2((i + .5) / 4., (vLook.y + .5) / uPalRows)).rgb; }

void main()
{
    vec4 c = texture(map, vUv);
    // 0 none, 1 gold(elite), 2 red(alpha), 3 white(player), 4 cyan(capture), 5+h shiny (h = hue/6.2832), 7 violet(Dominante),
    // 8 green(Invocador), 9+h shiny colours without an outline (Aspecto variocolor, the player), 10+h the same with the white one.
    float code = vFx.z;
    // 11+h / 12+h / 13+h: the same three looks with the tint of the species in h (SHINY_TINT) instead of the hue shift: no outline, white, rainbow.
    // 20 / 21 / 22: Formas Máximas (game/forms.ts): Dinamax, Gigamax (its colour in vTint.rgb) and megaevolución.
    float formMode = code > 19.5 ? floor(code + .5) - 19. : 0.;
    float shinyHue = ((code > 4.9 && code < 6.5) || (code > 8.9 && code < 10.95)) ? fract(code) * 6.2832 : -1.;
    float tintHue = code > 10.95 && code < 19.5 ? fract(code) * 6.2832 : -1.;
    // A Forma Máxima wears the shiny colour too: its tint weight, negative, carries it (-(1 + hue) shiny, -(10 + tint) tinted species; shinyFormW),
    // applied to the body before the form's own glow. Positive weights are the usual status tint.
    float fHue = -1., fTint = -1.;
    if (formMode > .5 && vTint.w < -.5) { if (vTint.w < -9.5) fTint = (-vTint.w - 10.) * 6.2832; else fHue = (-vTint.w - 1.) * 6.2832; }
    float tintW = max(vTint.w, 0.);
    float outline = formMode > .5 ? 0. : code > 12.95 ? 5. : code > 10.95 ? (code > 11.95 ? 3. : 0.) : code > 9.95 ? 3. : code > 8.9 ? 0. : code;
    // The code's fraction .3 = «Reducir destellos» (game/forms.ts formShade): the form effects pulse and flicker at a third of the speed.
    float fT = uTime * (fract(code) > .2 && formMode > .5 ? .3 : 1.);
    vec3 formCol = formMode < 1.5 ? vec3(1., .14, .3) : vTint.rgb;
    float a = c.a;
    vec3 col = c.rgb;
    // Looks that draw an outline (shadow 6, neon 8, ink 10, flame 11): it replaces the code's one.
    float lk = vLook.x;
    bool lookOut = lk > 5.5 && (lk < 6.5 || (lk > 7.5 && lk < 8.5) || (lk > 9.5 && lk < 11.5) || lk > 12.5);
    if (a < 0.5)
    {
        // Formas Máximas: each kind has its own look. Dinamax: a red pulsing energy outline with flame tongues. Gigamax: the same in the form's
        // colour with crackling white sparks. Mega: NO outline, only sparse prismatic sparkles around it (the pearly sheen is inside the body).
        if (formMode > .5)
        {
            vec2 tx = uTexel, px = floor(vUv / tx);
            float n1 = max(max(alphaAt(vUv + vec2(tx.x, 0.)), alphaAt(vUv - vec2(tx.x, 0.))), max(alphaAt(vUv + vec2(0., tx.y)), alphaAt(vUv - vec2(0., tx.y))));
            float n2 = max(max(alphaAt(vUv + vec2(2. * tx.x, 0.)), alphaAt(vUv - vec2(2. * tx.x, 0.))), max(alphaAt(vUv + vec2(0., 2. * tx.y)), alphaAt(vUv - vec2(0., 2. * tx.y))));
            if (formMode > 2.5)
            {
                float hs = hash(px + floor(fT * 5.));
                vec3 pc = .65 + .35 * cos(fT * 3. + (px.x + px.y) * .25 + vec3(0., 2.1, 4.2));
                if ((n1 > .5 && hs > .86) || (n2 > .5 && hs > .95)) { fragColor = vec4(srgbToLin(mix(pc, vec3(1.), .4)) * 1.5, 1.); return; }
                discard;
            }
            if (n1 > .5) { fragColor = vec4(srgbToLin(mix(formCol, vec3(1.), .2)) * (1.45 + .35 * sin(fT * 7.)), 1.); return; }
            for (int k = 2; k < 7; k++)
            {
                float fk = float(k);
                if (alphaAt(vUv - vec2(0., fk * tx.y)) > .5 && hash(vec2(px.x * 1.37, floor(fT * 11. + px.x * .41))) > fk / (formMode > 1.5 ? 9. : 7.5))
                {
                    fragColor = vec4(srgbToLin(mix(mix(formCol, vec3(1.), .25), formCol * .55, fk / 7.)) * 1.8, 1.);
                    return;
                }
            }
            if (formMode > 1.5)
            {
                // Gigamax: white-hot sparks of current flicker around the silhouette, a step farther out than the outline.
                float n3 = max(max(alphaAt(vUv + vec2(3. * tx.x, 0.)), alphaAt(vUv - vec2(3. * tx.x, 0.))), max(alphaAt(vUv + vec2(0., 3. * tx.y)), alphaAt(vUv - vec2(0., 3. * tx.y))));
                if (n3 > .5 && hash(px * 1.7 + floor(fT * 14.)) > .9) { fragColor = vec4(vec3(2.1, 2.1, 2.3), 1.); return; }
            }
            if (n2 > .5 && hash(px + floor(fT * 9.)) > .55) { fragColor = vec4(srgbToLin(formCol) * 1.5, 1.); return; }
            discard;
        }
        if (lookOut)
        {
            float n = max(max(alphaAt(vUv + vec2(uTexel.x, 0.)), alphaAt(vUv - vec2(uTexel.x, 0.))), max(alphaAt(vUv + vec2(0., uTexel.y)), alphaAt(vUv - vec2(0., uTexel.y))));
            if (n < 0.5) discard;
            if (lk > 12.5)
            {
                vec4 rm = lkRim(lk, vec2(floor((vUv.x - vRect.x) / uTexel.x), floor((vRect.w - vUv.y) / uTexel.y)), lookPal(1.), lookPal(2.), lookPal(3.));
                if (rm.a < .5) discard;
                fragColor = vec4(srgbToLin(rm.rgb), 1.);
                return;
            }
            bool ink = lk > 9.5 && lk < 10.5;
            vec3 oc = srgbToLin(lookPal(lk < 6.5 ? 3. : ink ? 0. : 2.));
            if (!ink) oc *= 1.6 * (0.75 + 0.25 * sin(uTime * 8.));
            fragColor = vec4(oc, 1.);
            return;
        }
        if (outline > 0.5)
        {
            float n = max(max(alphaAt(vUv + vec2(uTexel.x, 0.)), alphaAt(vUv - vec2(uTexel.x, 0.))), max(alphaAt(vUv + vec2(0., uTexel.y)), alphaAt(vUv - vec2(0., uTexel.y))));
            if (n < 0.5) discard;
            vec3 oc = outline < 1.5 ? vec3(1., .85, .2) : outline < 2.5 ? vec3(1., .15, .1) : outline < 3.5 ? vec3(1.) : outline < 4.5 ? vec3(.3, 1., 1.)
                : outline > 7.5 ? vec3(.35, 1., .4) : outline > 6.5 ? vec3(.85, .35, 1.) : 0.6 + 0.4 * cos(uTime * 4. + vUv.y * 40. + vec3(0., 2.1, 4.2));
            float pulse = 0.75 + 0.25 * sin(uTime * 8.);
            fragColor = vec4(oc * (outline < 3.5 && outline > 2.5 ? 1. : 1.6 * pulse), 1.);
            return;
        }
        discard;
    }
    // Dissolve (death): vFx.y in [0..1].
    float diss = vFx.y;
    if (diss > 0.)
    {
        float n = hash(floor(vUv / uTexel));
        if (n < diss) discard;
        if (n < diss + 0.12) { fragColor = vec4(vec3(1., .95, .7) * 2.2, 1.); return; }
    }
    if (lk > 0.5)
    {
        vec2 xy = vec2(floor((vUv.x - vRect.x) / uTexel.x), floor((vRect.w - vUv.y) / uTexel.y));
        float ed = 0.;
        if (lk > 12.5)
        {
            vec2 tx = uTexel;
            float n1 = min(min(alphaAt(vUv + vec2(tx.x, 0.)), alphaAt(vUv - vec2(tx.x, 0.))), min(alphaAt(vUv + vec2(0., tx.y)), alphaAt(vUv - vec2(0., tx.y))));
            float n2 = min(min(alphaAt(vUv + vec2(2. * tx.x, 0.)), alphaAt(vUv - vec2(2. * tx.x, 0.))), min(alphaAt(vUv + vec2(0., 2. * tx.y)), alphaAt(vUv - vec2(0., 2. * tx.y))));
            ed = n1 < .5 ? 2. : n2 < .5 ? 1. : 0.;
        }
        col = srgbToLin(lookColor(lk, linToSrgb(col), xy, ed, lookPal(0.), lookPal(1.), lookPal(2.), lookPal(3.)));
    }
    if (fHue >= 0.) col = hueShift(col, fHue);
    if (fTint >= 0.) col = srgbToLin(shinyTint(linToSrgb(col), fTint));
    // Formas Máximas: giants glow red / in their colour with energy climbing the body; a mega gets a pearly prismatic sheen instead.
    if (formMode > .5)
    {
        vec2 tx = uTexel, px = floor(vUv / tx);
        float e1 = min(min(alphaAt(vUv + vec2(tx.x, 0.)), alphaAt(vUv - vec2(tx.x, 0.))), min(alphaAt(vUv + vec2(0., tx.y)), alphaAt(vUv - vec2(0., tx.y))));
        float e2 = min(min(alphaAt(vUv + vec2(2. * tx.x, 0.)), alphaAt(vUv - vec2(2. * tx.x, 0.))), min(alphaAt(vUv + vec2(0., 2. * tx.y)), alphaAt(vUv - vec2(0., 2. * tx.y))));
        float rim = e1 < .5 ? 1. : e2 < .5 ? .45 : 0.;
        vec3 fl = srgbToLin(formCol);
        if (formMode < 2.5)
        {
            float band = smoothstep(.82, 1., fract(px.y * .05 - fT * 1.1 + sin(px.x * .2) * .15));
            // Kept light inside: the sprite must stay clean and readable, the energy lives on the outline (outside branch).
            float bone = formMode > 1.5 ? step(.994, hash(px + floor(fT * 8.))) : 0.;
            col = mix(col, col * vec3(1.12, .86, .9), .06) + fl * (rim * .5 + band * .1) + vec3(bone * .35);
        }
        else
        {
            // Mega: the colours of its stone slide over the body like on a pearl; a bright streak crosses it now and then and a few glints sparkle.
            vec3 pearl = srgbToLin(.62 + .38 * cos(fT * 2. + (px.x + px.y) * .05 + vec3(0., 2.1, 4.2)));
            float sweep = smoothstep(.93, 1., fract((px.x + px.y) * .02 - fT * .45));
            float glint = step(.993, hash(px + floor(fT * 6.)));
            // A mega with no sheet of its own (vTint.rgb is its accent, black when it has one) is nudged towards its stone's colour.
            if (max(vTint.r, max(vTint.g, vTint.b)) > .01) { vec3 ac = srgbToLin(vTint.rgb); col = mix(col, col * (ac * 1.6 + .25), .3) + ac * .03; }
            col = col * 1.05 + pearl * (rim * .3 + .04) + vec3(sweep * .35 + glint * .8);
        }
    }
    if (shinyHue >= 0.) col = hueShift(col, shinyHue);
    if (tintHue >= 0.) col = srgbToLin(shinyTint(linToSrgb(col), tintHue));
    col *= uLight;
    // Status tint: rgb multiplier with strength in w. w over 1: the Aspecto Espectral (spectralTint), a pale violet ghost
    // whatever the species' colours, like SPECTRAL_FILTER in the menus (a multiplier left a green Bulbasaur green).
    if (tintW > 1.)
    {
        float l = dot(col, vec3(.299, .587, .114));
        col = mix(col, l * vec3(1.1, .78, 1.75) * 1.3 + vec3(.05, .025, .11), tintW - 1.);
    }
    else col = mix(col, col * vTint.rgb * 1.4 + vTint.rgb * 0.12, tintW);
    // Bottom shading for grounding.
    col *= mix(0.82, 1.05, smoothstep(0.0, 0.5, vLocal.y));
    // Hit flash.
    col = mix(col, vec3(1.), vFx.x);
    float fog = smoothstep(uFogNear, uFogFar, vFogDepth);
    col = mix(col, uFogColor, fog);
    fragColor = vec4(col, 1.);
}
)";
}
