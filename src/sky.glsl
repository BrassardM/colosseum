const float RANDOM_OFFSET = 17.0f;
const float FLICKER_DENSITY = 0.5f;
const float PI = 3.14159265; // 3589793238462643383
const float FLICKER_SPEED = 0.8f;
const float FLICKER_SIZE_FACTOR = 0.1f;
const float FLICKER_BRIGHT_FACTOR = 0.9f;

layout(binding = 5) uniform sampler3D u_noise;

// stars (uses hashing function to make stars placement determinsitic)
// 3 -> 1 [0,1)
float hash31(vec3 p) {
    p = fract(p * 0.1031);
    p += dot(p, p.zyx + 31.32);
    return fract((p.x + p.y) * p.z);
}

// 3 -> 3 [0,1)
vec3 hash33(vec3 p) {
    p = fract(p * vec3(0.1031, 0.1030, 0.0973));
    p += dot(p, p.yxz + 33.33);
    return fract((p.xxy + p.yxx) * p.zyx);
}

// hotter a star the more blue it is
vec3 star_color(float t) {
    vec3 red = vec3(1.0, 0.55, 0.35);
    vec3 white = vec3(1.0, 0.95, 0.9);
    vec3 blue = vec3(0.65, 0.78, 1.0);
    return t < 0.5 ? mix(red, white, t * 2.0) : mix(white, blue, t * 2.0 - 1.0);
}

// calculates star and color inside of a cell
vec3 star_in_cell(float time, vec3 cell, vec3 dir, float cells, float density, float size, float max_brightness, float seed)
{
    vec3 key = cell + seed;
    vec3 h = hash33(key);
    if (h.x > density) return vec3(0.0);

    vec3 star_dir = normalize(cell + 0.2 + 0.6 * hash33(key + RANDOM_OFFSET));
    float d = length(dir - star_dir);
    float brightness = max_brightness * pow(h.y, 6.0);

    // flicker based on time
    vec3 f = hash33(key + 41.0);
    if (f.z < FLICKER_DENSITY) {
        float speed = 1.0 + FLICKER_SPEED * f.x;
        float phase = f.y * 2 * PI;
        float flicker = 0.5f * sin(time * speed + phase) + 0.5f * sin(time * speed * 2.67 + phase * 1.4); // two sin waves with different rhythm
        size *= 1.0f + FLICKER_SIZE_FACTOR * flicker;
        brightness *= 1.0f + FLICKER_BRIGHT_FACTOR * flicker;
    }

    float glow = exp(-d * d / (size * size));
    return star_color(pow(h.z, 2.0f)) * brightness * glow;
}

vec3 star_layer(vec3 dir, float time, float cells, float density, float size, float max_brightness, float seed) {
    vec3 p = dir * cells;
    vec3 base = floor(p - 0.5);
    vec3 color = vec3(0.0);
    // calculates 2 x 2 x 2 cells so stars dont get cut off
    for (int z = 0; z < 2; ++z)
        for (int y = 0; y < 2; ++y)
            for (int x = 0; x < 2; ++x)
                color += star_in_cell(time, base + vec3(x, y, z), dir, cells, density, size, max_brightness, seed);
    return color;
}

vec3 stars(vec3 dir, float time) {
    vec3 color = vec3(0.0f);
    color += star_layer(dir, time, 80.0, 0.0002, 0.002, 10.0f, 6767);
    color += star_layer(dir, time, 200.0, 0.005, 0.0012, 1.5f, 40);
    color += star_layer(dir, time, 300.0, 0.009, 0.00038, 1.3f, 0);
    return color;
}

// nebula
const float NOISE_PERIOD = 16.0f; // fixed MUST MATCH the one in NOISE COMP . GLSL
const float NEBULA_SHELL_START = 1.0f; // coords in noise
const float NEBULA_SHELL_END = 2.0; // NOT IN WORLD SPACE
const int NEBULA_STEPS = 24;
const float NEBULA_SCALE = 5.0f;
const float NEBULA_SPEED = 0.05f;
const float NEBULA_CUTOFF = 0.70f; // more empty space the higher this is
const float NEBULA_DENSITY = 1.0f; // how thick ts is
const float NEBULA_GLOW = 0.3;
const float NEBULA_ABSORB = 2.0f;
const float NEBULA_SOFTNESS = 0.15f;

const vec3 NEBULA_COLOR_1 = vec3(0.2, 0.2, 0.5);
const vec3 NEBULA_COLOR_2 = vec3(0.1, 0.4, 0.9);


float noise_tex(vec3 p) {
    return texture(u_noise, p / NOISE_PERIOD).r;
}

// fbm stands for Fractal Brownian Motion sums a base noise fucntion
float fbm(vec3 p, float time, int n) {
    float sum = 0.0f;
    float amp = 0.5f;
    // 5 octaves
    for (int i = 0; i < n; ++i) {
        float fi = float(i);
        vec3 flow = vec3(sin(fi * 1.7), cos(fi * 2.3), sin(fi * 3.1)); // for the motion part 3.1 1.7 and 2.3 are legit random
        sum += amp * noise_tex(p + flow * time * NEBULA_SPEED * (fi + 1.0f)); // finer octaves (octave is the iteration of noise btw) change faster
        p = p * 2.03 + 17.1; // random numbers but ensures a different sample for the fbm
        amp *= 0.5f;
    }
    return sum / (1.0 - amp);
}

vec3 nebula_color(vec3 p)
{
    float t = noise_tex(p * 0.7 + 40.0);
    return mix(NEBULA_COLOR_1, NEBULA_COLOR_2, smoothstep(0.3, 0.7, t));
}

vec4 nebula(vec3 dir, float time) {
    float step_len = (NEBULA_SHELL_START / NEBULA_SHELL_END) / float(NEBULA_STEPS);
    vec3 light = vec3(0.0f);
    float transmittance = 1.0f;
    
    for (int i = 0; i < NEBULA_STEPS; ++i) {
        vec3 p = dir * (NEBULA_SHELL_START + (float(i) + 0.5f) * step_len); // p is the position along the ray
        vec3 q = p * NEBULA_SCALE; // postion in noise texture space

        float n = fbm(q, time, 3); // noise
        float density = smoothstep(NEBULA_CUTOFF, NEBULA_CUTOFF + NEBULA_SOFTNESS, n) * NEBULA_DENSITY;
        if (density > 0.0f) {
            vec3 emission = nebula_color(q) * density * NEBULA_GLOW;
            light += transmittance * emission * step_len;
            transmittance *= exp(-density * NEBULA_ABSORB * step_len); // beer lambert

            if (transmittance < 0.01) break;
        }
    }

    return vec4(light, transmittance);
}

// galaxy
struct Galaxy {
    vec3  center;
    vec3 core_col;
    vec3 arm_col;
    float size;
    float tilt;
    float angle;
    float arms;
    float seed;
};

const int GALAXY_COUNT = 5;
const Galaxy GALAXIES[GALAXY_COUNT] = Galaxy[](
    // large face-on spiral: icy white core, deep blue arms
    Galaxy(normalize(vec3(0.35, 0.55, -0.75)), vec3(0.85, 0.9, 1.0), vec3(0.3, 0.5, 1.0),
        0.06, radians(50.0), 0.4, 2.0, 0.0),

    // edge-on streak: pale blue throughout
    Galaxy(normalize(vec3(-0.80, 0.25, 0.55)), vec3(0.8, 0.88, 1.0), vec3(0.5, 0.65, 1.0),
        0.04, radians(24.0), 2.1, 2.0, 40.0),

    // small and distant: blue-violet arms
    Galaxy(normalize(vec3(0.10, 0.80, 0.60)), vec3(0.85, 0.85, 1.0), vec3(0.45, 0.4, 1.0),
        0.018, radians(55.0), 1.2, 3.0, 85.0),

    // cool steel-blue
    Galaxy(normalize(vec3(0.85, -0.10, 0.50)), vec3(0.9, 0.92, 1.0), vec3(0.4, 0.55, 0.85),
        0.03, radians(40.0), 0.9, 2.0, 130.0),

    // young star-forming galaxy: cyan-blue arms
    Galaxy(normalize(vec3(-0.30, -0.35, -0.88)), vec3(0.85, 0.95, 1.0), vec3(0.2, 0.7, 1.0),
        0.035, radians(35.0), 2.7, 4.0, 175.0)
);

vec3 galaxy(vec3 dir, Galaxy g, float time)
{
    if (dot(dir, g.center) < cos(g.size * 3.0)) return vec3(0.0);   // outside: skip everything below

    // 2D coordinates on the sky around the galaxy
    vec3 right = normalize(cross(g.center, abs(g.center.y) < 0.99 ? vec3(0, 1, 0) : vec3(1, 0, 0)));
    vec3 up = cross(right, g.center);
    vec2 uv = vec2(dot(dir, right), dot(dir, up)) / g.size;

    float c = cos(g.angle), s = sin(g.angle);
    uv = mat2(c, -s, s, c) * uv;
    uv.y /= max(cos(g.tilt), 0.08);

    float r = length(uv);
    float theta = atan(uv.y, uv.x);

    // arms + noise that follows them
    float swirl = theta - log(r + 0.01) * 4.0 / g.arms + time * 0.122;
    vec2  suv = vec2(cos(swirl), sin(swirl)) * r;
    float spiral = pow(0.5 + 0.5 * cos(g.arms * swirl), 3.0);
    float clumps = smoothstep(0.3, 0.8, fbm(vec3(suv * vec2(0.5, 2.0), g.seed), 0.0, 2));
    float dust = smoothstep(0.55, 0.75, fbm(vec3(suv * vec2(1.0, 4.0), g.seed + 50.0), 0.0, 3));

    float bulge = exp(-r * r * 100.0);
    float disk = exp(-r * 3.0);

    vec3 col = g.core_col * bulge * 4.0 + g.arm_col * disk * spiral * clumps * 0.8;
    return col * (1.0 - 0.6 * dust);
}

vec3 galaxies(vec3 dir, float time)
{
    vec3 c = vec3(0.0);
    for (int i = 0; i < GALAXY_COUNT; ++i)
        c += galaxy(dir, GALAXIES[i], time);
    return c;
}

// shooting stars
const int SHOOT_CHANNELS = 8; // 8 meteors max
const float SHOOT_PERIOD = 0.7f; // seconds per channel
const float SHOOT_CHANCE = 0.2f;
const float SHOOT_ARC = 0.2f; // how far it travels
const float SHOOT_TAIL = 0.15;
const float SHOOT_WIDTH = 0.00025;
const float SHOOT_BRIGHTNESS = 8.0f;

vec3 shooting_stars(vec3 dir, float time) {
    vec3 color = vec3(0.0f);
    const float END = 1.0 + SHOOT_TAIL / SHOOT_ARC;
    for (int i = 0; i < SHOOT_CHANNELS; ++i) {
        float c = float(i);
        float t = time / SHOOT_PERIOD + c * 0.37; // *0.37 is a random number just so we dont get the guys shooting at the same time (pause)
        float seed = floor(t); // 
        float local = fract(t); // clock

        vec3 h = hash33(vec3(seed, c, 7.0));
        if (h.x > SHOOT_CHANCE) continue;
        float duration = 0.15 + 0.3 * h.y;
        if (local > END) continue;
        float progress = local / duration;
        vec3 h2 = hash33(vec3(seed, c, 17.0));
        vec3 h3 = hash33(vec3(seed, c, 13.0));
        vec3 start = normalize(h2 * 2.0 - 1.0);
        vec3 axis = normalize(cross(start, h3 * 2.0 - 1.0));
        vec3 side = cross(axis, start);
        float off = dot(dir, axis); // distance from the path
        float along = atan(dot(dir, side), dot(dir, start)); // angle along the path
        float head_pos = min(progress, 1.0) * SHOOT_ARC;
        float tail_end = progress * SHOOT_ARC - SHOOT_TAIL;
        if (along > head_pos || along < tail_end) continue;
        float thickness = exp(-off * off / (SHOOT_WIDTH * SHOOT_WIDTH));
        float tail = 1.0 - (head_pos - along) / SHOOT_TAIL;
        float fade_in = smoothstep(0.0, 0.1, progress);
        float burn = progress > 1.0 ? 0.6 : 1.0;
        color += vec3(1.0, 0.95, 0.85) * SHOOT_BRIGHTNESS * thickness * tail * tail * fade_in * burn;
    }
    return color;
}

// background
const vec3  BG_COLOR_1 = vec3(0.001, 0.001, 0.003);
const vec3  BG_COLOR_2 = vec3(0.002, 0.0015, 0.005);
const float BG_SCALE = 1.5;

vec3 background(vec3 dir)
{
    float n = fbm(dir * BG_SCALE + 100.0, 0.0, 1);
    return mix(BG_COLOR_1, BG_COLOR_2, smoothstep(0.3, 0.7, n));
}

// constellations
struct Constellation {
    vec3 center;
    float scale;
    float radius; // get out quick
    int first_star, star_count;
    int first_line, line_count;
};

// xy = position in the constellation's 2D space, z = brightness
const vec3 CON_STARS[] = vec3[](
    // dipper (0..6)
    vec3(-1.9, 0.4, 6.0), vec3(-1.0, 0.5, 5.0), vec3(-0.2, 0.45, 5.0), vec3(0.5, 0.2, 4.0),
    vec3(0.7, -0.6, 5.0), vec3(1.7, -0.8, 6.0), vec3(1.9, 0.0, 5.0),

    // W (7..11)
    vec3(-2.0, 0.5, 5.0), vec3(-1.0, -0.5, 6.0), vec3(0.0, 0.2, 5.0), vec3(1.0, -0.6, 6.0),
    vec3(2.0, 0.4, 4.0),

    // hunter (12..19): shoulders, head, belt x3, feet
    vec3(-1.0, 1.6, 5.0), vec3(1.1, 1.8, 7.0), vec3(0.0, 2.4, 3.5),
    vec3(-0.4, 0.1, 5.0), vec3(0.0, 0.0, 5.0), vec3(0.4, -0.1, 5.0),
    vec3(-1.2, -1.8, 5.0), vec3(1.0, -1.6, 7.0),

    // swan (20..27): tail, centre, neck, head, left wing x2, right wing x2
    vec3(0.0, 2.2, 7.0), vec3(0.0, 0.5, 5.0), vec3(0.0, -0.8, 4.0), vec3(0.0, -2.0, 5.0),
    vec3(-1.4, 0.7, 5.0), vec3(-2.2, 0.0, 4.0), vec3(1.4, 0.4, 5.0), vec3(2.1, -0.4, 4.0),

    // scorpion (28..38): claws x3, heart, body, tail curl, stinger
    vec3(-1.8, 2.0, 4.0), vec3(-2.2, 1.2, 5.0), vec3(-2.0, 0.4, 4.0),
    vec3(-1.2, 1.0, 8.0),
    vec3(-0.6, 0.4, 5.0), vec3(0.0, -0.4, 4.0), vec3(0.4, -1.3, 4.0),
    vec3(1.2, -1.9, 5.0), vec3(2.0, -1.6, 5.0), vec3(2.3, -0.9, 6.0), vec3(1.9, -0.5, 6.0)
    );

// indices are local to each constellation
const ivec2 CON_LINES[] = ivec2[](
    // dipper (0..6)
    ivec2(0, 1), ivec2(1, 2), ivec2(2, 3), ivec2(3, 4), ivec2(4, 5), ivec2(5, 6), ivec2(6, 3),

    // W (7..10)
    ivec2(0, 1), ivec2(1, 2), ivec2(2, 3), ivec2(3, 4),

    // hunter (11..18)
    ivec2(2, 0), ivec2(2, 1), ivec2(0, 3), ivec2(1, 5),
    ivec2(3, 4), ivec2(4, 5), ivec2(3, 6), ivec2(5, 7),

    // swan (19..25)
    ivec2(0, 1), ivec2(1, 2), ivec2(2, 3), ivec2(1, 4), ivec2(4, 5), ivec2(1, 6), ivec2(6, 7),

    // scorpion (26..35)
    ivec2(0, 3), ivec2(1, 3), ivec2(2, 3), ivec2(3, 4), ivec2(4, 5),
    ivec2(5, 6), ivec2(6, 7), ivec2(7, 8), ivec2(8, 9), ivec2(9, 10)
    );

const int CONSTELLATION_COUNT = 5;
const Constellation CONSTELLATIONS[CONSTELLATION_COUNT] = Constellation[](
    Constellation(normalize(vec3(0.75, 0.55, 0.20)), 0.050, 3.2, 0, 7, 0, 7),  // dipper
    Constellation(normalize(vec3(-0.55, 0.65, -0.45)), 0.040, 3.2, 7, 5, 7, 4),  // W
    Constellation(normalize(vec3(0.00, 0.30, -1.00)), 0.060, 3.2, 12, 8, 11, 8),  // hunter
    Constellation(normalize(vec3(-0.70, 0.60, 0.35)), 0.050, 3.2, 20, 8, 19, 7),  // swan
    Constellation(normalize(vec3(0.30, 0.25, 0.92)), 0.055, 3.2, 28, 11, 26, 10)  // scorpion
);

const float CON_STAR_SIZE = 0.0009;
const float CON_LINE_WIDTH = 0.0007;
const vec3  CON_LINE_COLOR = vec3(0.4, 0.55, 1.0) * 0.02;

float segment_distance(vec2 p, vec2 a, vec2 b)
{
    vec2 ab = b - a;
    float t = clamp(dot(p - a, ab) / dot(ab, ab), 0.0, 1.0);
    return length(p - (a + ab * t));
}

vec3 constellation(vec3 dir, Constellation k) {
    if (dot(dir, k.center) < cos(k.radius * k.scale)) return vec3(0.0f);
    vec3 right = normalize(cross(k.center, abs(k.center.y) < 0.99 ? vec3(0, 1, 0) : vec3(1, 0, 0)));
    vec3 up = cross(right, k.center);
    vec2 uv = vec2(dot(dir, right), dot(dir, up)) / k.scale;
    vec3 color = vec3(0.0);
    for (int i = 0; i < k.star_count; ++i) {
        vec3 s = CON_STARS[k.first_star + i];
        float d = length(uv - s.xy) * k.scale;
        float size = hash31(dir) * 0.005 + CON_STAR_SIZE;
        color += vec3(1.0, 0.95, 0.9) * s.z * exp(-d * d / (CON_STAR_SIZE * CON_STAR_SIZE));
    }
    for (int i = 0; i < k.line_count; ++i) {
        ivec2 l = CON_LINES[k.first_line + i];
        vec2 a = CON_STARS[k.first_star + l.x].xy;
        vec2 b = CON_STARS[k.first_star + l.y].xy;
        float d = segment_distance(uv, a, b) * k.scale;
        color += CON_LINE_COLOR * exp(-d * d / (CON_LINE_WIDTH * CON_LINE_WIDTH));
    }
    return color;
}

vec3 constellations(vec3 dir) {
    vec3 c = vec3(0.0);
    for (int i = 0; i < CONSTELLATION_COUNT; ++i)
        c += constellation(dir, CONSTELLATIONS[i]);
    return c;
}

// black hole
const vec3 BH_OFFSET = vec3(0.00f, 0.00f, 0.00f);
const float BH_VIEW_DISTANCE = 22.0f;
const float BH_BOUND = 18.0f;
const int BH_STEPS = 150;
// disk
const float BH_DISK_TILT = radians(80.0);
const float BH_DISK_TILT_FREQ = 0.12f;
const float BH_DISK_TILT_AMP = 2.6f;
const float BH_DISK_BASE_THICKNESS = 0.03; // before flare inner radius
const float BH_DISK_FLARE = 0.015;
const float BH_DISK_IN = 3.0f; // innermost safe orbit (without getting sucked in PAUSE)
const float BH_DISK_OUT = 10.5f;
const float BH_DISK_DENSITY = 1.0f;
const float BH_DISK_ABSORB = 0.8f;
const float BH_DISK_BRIGHT = 20.0f;
const float BH_TEMPERATURE_TUNING_FACTOR = 2.7f;
const float BH_SPIN = 5.05f; 
const float BH_SPIRAL = 0.8f;
const float BH_STRAND_AROUND = 2.0f;
const float BH_STRAND_ACROSS = 3.0f;
const float BH_STRAND_FLOOR = 0.25f;
const float BH_STRAND_CONTRAST = 1.25f;
const float BH_WARP = 1.5f;
const float BH_STRANDINESS = 0.3f;
const float BH_CYCLE = 20.0f;
const float BH_HALO_IN = 2.0f;
const float BH_HALO_OUT = 16.0f;
const float BH_HALO_THICK = 0.5f; // half thickness
const float BH_HALO_FLARE = 0.25f;
const float BH_HALO_DENSITY = 0.08f;
const float BH_HALO_ABSORB = 0.3f;
const float BH_HALO_BRIGHT = 0.6f;
const float BH_HALO_SCALE = 0.35f;
const float BH_HALO_SPIN = 0.03f;
const vec3 BH_HALO_COLOR = vec3(0.35f, 0.55f, 1.0f);
const float BH_WISP_LIFT = 3.0f;
const float BH_WISP_TAIL = 0.05f;

struct bhr {
    vec3  dir;
    vec3  light;
    float transmittance;
    bool  captured;
};

// Indigo Quilez ts just the quuadratic formula u take R^2 = (p+v*t) and try to find intersect if h is negative then no real solution
// p is in black hole space and black hole is centered at 0 0 assuming (hence the R^2 and not (R + center)^2)
// v is the direction
float sph_intersect(vec3 p, vec3 v, float r) {
    float b = dot(p, v);
    float c = dot(p, p) - r * r;
    float h = b * b - c;
    if (h < 0.0) return -1.0;
    return -b - sqrt(h); // b - sqrt h is the first solution + sqrt h is the second (where the ray exists)
}

float disk_temperature(float r) {
    float x = BH_DISK_IN / r;
    return BH_TEMPERATURE_TUNING_FACTOR * pow(x, 0.75) * pow(max(1.0 - sqrt(x), 0.0), 0.25); // Shakura & Sunyaev equation for thin accretion disk
}

vec3 heat_color(float t)
{
    vec3 red = vec3(1.0, 0.25, 0.05);
    vec3 orange = vec3(1.0, 0.6, 0.25);
    vec3 white = vec3(1.0, 0.95, 0.9);
    vec3 blue = vec3(0.55, 0.7, 1.0);
    return t < 0.5 ? mix(red, orange, t / 0.5)
        : t < 0.85 ? mix(orange, white, (t - 0.5) / 0.35)
        : mix(white, blue, (t - 0.85) / 0.15);
}

vec3 disk_emission(vec3 normal, vec3 ray_pos, vec3 view, float r, float density) {
    vec3 tangent = normalize(cross(normal, ray_pos));
    float speed = sqrt(0.5 / max(r, BH_DISK_IN)); // kepler speed
    vec3 gas_vel = tangent * speed;
    float toward = dot(gas_vel, -view); // speed gas is moving toward camera
    float g = 1.0f / (1.0f - toward); // doppler factor (how much the gas motion changes the light) (dependent on the speed of the gas) 

    float t = clamp(disk_temperature(r) * g, 0.0f, 1.0f);
    return heat_color(pow(t, 3.0)) * t * t * BH_DISK_BRIGHT * density * pow(g, 3.5);
}

vec2 disk_pattern(float base_theta, float r, float y, float omega, float rot_time, float seed, float time)
{
    float theta = base_theta - omega * rot_time;
    vec3 q = vec3(cos(theta) * BH_STRAND_AROUND,
        sin(theta) * BH_STRAND_AROUND,
        r * BH_STRAND_ACROSS + y * 4.0) + seed;

    vec3 warp = vec3(noise_tex(q * 0.3 + 3.1),
        noise_tex(q * 0.3 + 7.4),
        noise_tex(q * 0.3 + 11.9)) * 2.0 - 1.0; // legit random numbers
    q += warp * BH_WARP;

    float n = fbm(q, time * 3.0, 4);
    float clumps = fbm(q * 0.5 + 20.0, 0.0, 2);
    return vec2(n, clumps);
}

bhr black_hole(vec3 dir, vec3 sun_dir, float time) {
    bhr res = bhr(dir, vec3(0.0f), 1.0f, false);
    
    vec3 p = (sun_dir + BH_OFFSET)*BH_VIEW_DISTANCE;
    vec3 v = dir;

    // disk calcs
    vec3 fwd = normalize(-p);
    vec3 side = normalize(cross(fwd, abs(fwd.y) < 0.99 ? vec3(0, 1, 0) : vec3(1, 0, 0)));
    vec3 upv = cross(side, fwd);
    float tilt = BH_DISK_TILT + radians(BH_DISK_TILT_AMP) * sin(time * BH_DISK_TILT_FREQ);
    vec3 disk_n = normalize(fwd * cos(tilt) + upv * sin(tilt)); // disk normal
    vec3 disk_e = cross(disk_n, side);

    float t = sph_intersect(p, v, BH_BOUND);
    if (t < 0.0f) return res;
    p += v * t; // get inside the radius (now the positon is where the intersections start (so we can get raymarchy ITB))
    float jitter = hash31(dir * 1000.0);
    p += v * jitter * 0.3;

    for (int i = 0; i < BH_STEPS; ++i) {
        float r = length(p);
        if (r < 1.0f) { // every unit is relative to this btw
            res.captured = true;
            break;
        }
        if (r > BH_BOUND && dot(p, v) > 0.0f) break; // left the sphere
        float dt = clamp(0.08 * r, 0.02f, 0.5f);
        
        // disks
        float disk_y = abs(dot(p, disk_n)); // distance to disk plane
        float disk_r = length(p - disk_n * dot(p, disk_n)); // projected point in the disk plane distance to the center
        float disk_h = BH_DISK_BASE_THICKNESS + disk_r * BH_DISK_FLARE;
        float core = disk_h * (4.0 + 0.5 * BH_WISP_LIFT);
        float extent = disk_h * (8.0 + 0.5 * BH_WISP_LIFT);
        bool in_ring = disk_r > BH_DISK_IN * 0.8 && disk_r < BH_DISK_OUT * 1.1;
        if (in_ring && disk_y < core) dt = min(dt, 0.3 * disk_h); // small steps
        else if (in_ring && disk_y < extent) dt = min(dt, 1.0 * disk_h); // medium steps
        
        float x = dot(p, side);
        float z = dot(p, disk_e);
        float y_signed = dot(p, disk_n);

        if (disk_y < extent) {
            float base = atan(z, x) + BH_SPIRAL * log(disk_r);
            float omega = BH_SPIN * sqrt(0.5f) * pow(disk_r, -1.5f); // keplar orbital speed

            float ph = fract(time / BH_CYCLE);
            vec2 a = disk_pattern(base, disk_r, y_signed, omega, ph * BH_CYCLE, 0.0, time);
            vec2 b = disk_pattern(base, disk_r, y_signed, omega, fract(ph + 0.5) * BH_CYCLE, 37.0, time);
            float wa = 1.0 - abs(2.0 * ph - 1.0);
            vec2 nc = mix(b, a, wa);


            float clumps = smoothstep(0.3, 0.75, nc.y);
            float cloud = smoothstep(0.35, 0.75, nc.x);
            float strands = pow(1.0 - abs(2.0 * nc.x - 1.0), 3.0);
            float detail = mix(cloud, strands, BH_STRANDINESS);

            float whispy_thickness = disk_h * (0.8 + 0.4 * clumps);
            float bump = (nc.y - 0.5) * BH_WISP_LIFT * disk_h;
            float yy = y_signed - bump;


            float radial = smoothstep(BH_DISK_IN, BH_DISK_IN + 0.5, disk_r)
                * smoothstep(BH_DISK_OUT, BH_DISK_OUT * 0.6, disk_r);
            float vertical = exp(-yy * yy / (whispy_thickness * whispy_thickness))
                + BH_WISP_TAIL * exp(-abs(yy) / (whispy_thickness * 2.0));
            float density = radial * vertical * BH_DISK_DENSITY * clumps * (BH_STRAND_FLOOR + BH_STRAND_CONTRAST * detail);
            if (density > 0.0f) { // which it should be btw
                res.light += res.transmittance * disk_emission(disk_n, p, v, disk_r, density) * (0.2 + 2.0 * detail) * dt;
                res.transmittance *= exp(-density * BH_DISK_ABSORB * dt);
                if (res.transmittance < 0.01f) { res.transmittance = 0.0f; break; }
            }
        }
        // halo
        float hh = BH_HALO_THICK + BH_HALO_FLARE * disk_r;
        float hd = exp(-disk_y / hh) * smoothstep(BH_HALO_IN, BH_HALO_IN + 1.5, disk_r)
            * smoothstep(BH_HALO_OUT, BH_HALO_OUT * 0.5, disk_r);
        if (hd > 0.01) {
            float a = time * BH_HALO_SPIN;
            vec3 hq = vec3(x * cos(a) - z * sin(a),
                dot(p, disk_n), x * sin(a) + z * cos(a)) * BH_HALO_SCALE + 50.0;
            float patchy = smoothstep(0.35, 0.8, fbm(hq, time, 2));
            hd *= patchy * BH_HALO_DENSITY;
            float lit = 1.0 / (1.0 + 0.04 * dot(p, p));
            res.light += res.transmittance * BH_HALO_COLOR * hd * BH_HALO_BRIGHT * lit * dt;
            res.transmittance *= exp(-hd * BH_HALO_ABSORB * dt); // lambert (again LOL)
        }
        // bend
        vec3 h = cross(p, v);
        vec3 accel = -1.5f * dot(h, h) * p / pow(r, 5.0f);
        v = normalize(v + accel * dt);
        p += v * dt;
    }

    res.dir = v;
    return res;
}

vec3 sky(vec3 dir, vec3 sun_dir, float time)
{
    bhr bh = black_hole(dir, sun_dir, time);
    vec3 far = vec3(0.0);
    if (!bh.captured && bh.transmittance > 0.0) {
        vec3 color = background(bh.dir) + stars(bh.dir, time) + galaxies(bh.dir, time) + shooting_stars(bh.dir, time) + constellations(bh.dir);
        vec4 neb = nebula(bh.dir, time);
        far = color * neb.a + neb.rgb;
    }
    return bh.light + bh.transmittance * far;
}