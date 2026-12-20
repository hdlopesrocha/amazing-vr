#extension GL_GOOGLE_include_directive : require

layout(set = 0, binding = 0, std140) uniform UBO {
    mat4 viewProj;
    mat4 view;
    vec4 camRight;    // xyz = right, w = simulation time
    vec4 camUp;       // xyz = up, w = view aspect
    vec4 camFwd;      // xyz = forward, w = tan(fovY/2)
    vec4 camPos;      // xyz = position, w = real time
    vec4 resolution;  // x = scene W, y = scene H, z = aspect, w = output mode
    vec4 palette[5];
    vec4 signals;     // A, A1, A2, A3
    vec4 signals2;    // MOD, MOD1, MOD2, MOD3
    vec4 motion;      // gyro magnitude, linear accel, V alpha, touch down
    vec4 pointer;     // x, y, drag dx, drag dy
    vec4 energies;    // heat, mass, flow, light
    vec4 fx;          // effect, fx time, beat phase, time dilation
    vec4 fx2;         // view index, view aspect, eye, variant
    vec4 style;       // style param, focus, extra x, extra y
    vec4 misc;        // palette blend, motion gain, sensors, unused
    vec4 menuCenterW; // xyz = world-space menu panel centre, w = half width
    vec4 menuRight;   // xyz = menu right axis, w = half height
    vec4 menuUp;      // xyz = menu up axis, w = visible flag
    vec4 menuNormal;  // xyz = panel normal pointing at the viewer, w = opacity
    vec4 menuMisc;    // x = projection aspect, y = tan(fovY/2), z = unused, w = VR eye optical-centre shift (post)
    vec4 audio;       // x = bass, y = mid, z = high, w = level (curved, live audio)
    vec4 audio2;      // x = audio beat envelope, y = live audio active, z,w = unused
} u;

float bandBass() { return clamp(u.audio.x, 0.0, 1.0); }
float bandMid() { return clamp(u.audio.y, 0.0, 1.0); }
float bandHigh() { return clamp(u.audio.z, 0.0, 1.0); }
float bandLevel() { return clamp(u.audio.w, 0.0, 1.0); }
float bandBeat() { return clamp(u.audio2.x, 0.0, 1.0); }
float bandActive() { return clamp(u.audio2.y, 0.0, 1.0); }

const float MD_PI = 3.141592653589793;
const float MD_TAU = 6.283185307179586;

vec3 pal(float x) {
    x = clamp(x, 0.0, 1.0) * 4.0;
    int i = int(floor(x));
    float f = x - float(i);
    f = f * f * (3.0 - 2.0 * f);
    int j = min(i + 1, 4);
    return mix(u.palette[i].rgb, u.palette[j].rgb, f);
}

vec3 palCyc(float x) {
    x = fract(x) * 4.0;
    int i = int(floor(x)) % 4;
    float f = fract(x);
    f = f * f * (3.0 - 2.0 * f);
    return mix(u.palette[i].rgb, u.palette[i + 1].rgb, f);
}

mat2 rot2(float a) {
    float c = cos(a), s = sin(a);
    return mat2(c, -s, s, c);
}

float hash11(float p) {
    p = fract(p * 0.1031);
    p *= p + 33.33;
    p *= p + p;
    return fract(p);
}
float hash21(vec2 p) {
    vec3 p3 = fract(vec3(p.xyx) * 0.1031);
    p3 += dot(p3, p3.yzx + 33.33);
    return fract((p3.x + p3.y) * p3.z);
}
vec2 hash22(vec2 p) {
    vec3 p3 = fract(vec3(p.xyx) * vec3(0.1031, 0.1030, 0.0973));
    p3 += dot(p3, p3.yzx + 33.33);
    return fract((p3.xx + p3.yz) * p3.zy);
}
vec3 hash33(vec3 p3) {
    p3 = fract(p3 * vec3(0.1031, 0.1030, 0.0973));
    p3 += dot(p3, p3.yxz + 33.33);
    return fract((p3.xxy + p3.yxx) * p3.zyx);
}
float hash31(float p) {
    return fract(sin(p * 127.1 + 311.7) * 43758.5453);
}

float vnoise(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    float a = hash21(i);
    float b = hash21(i + vec2(1.0, 0.0));
    float c = hash21(i + vec2(0.0, 1.0));
    float d = hash21(i + vec2(1.0, 1.0));
    return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}

float fbm(vec2 p) {
    float s = 0.0, a = 0.5;
    mat2 m = mat2(0.8, 0.6, -0.6, 0.8);
    for (int i = 0; i < 5; i++) {
        s += a * vnoise(p);
        p = m * p * 2.03 + 11.7;
        a *= 0.5;
    }
    return s;
}

float fbm3(vec2 p) {
    float s = 0.0, a = 0.5;
    mat2 m = mat2(0.8, 0.6, -0.6, 0.8);
    for (int i = 0; i < 3; i++) {
        s += a * vnoise(p);
        p = m * p * 2.07 + 7.3;
        a *= 0.5;
    }
    return s / 0.875;
}

float luma(vec3 c) {
    return dot(c, vec3(0.2126, 0.7152, 0.0722));
}

// Equirectangular map, matching Eq. (eq:equirect) of the report.
vec2 dirToEquirect(vec3 d) {
    float theta = atan(d.x, -d.z);
    float phi = asin(clamp(d.y, -1.0, 1.0));
    return vec2(theta / MD_TAU + 0.5, 0.5 - phi / MD_PI);
}

vec3 equirectToDir(vec2 uv) {
    float theta = MD_TAU * (uv.x - 0.5);
    float phi = MD_PI * (0.5 - uv.y);
    return vec3(cos(phi) * sin(theta), sin(phi), -cos(phi) * cos(theta));
}
