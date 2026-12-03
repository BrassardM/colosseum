#version 460
// the idea is you sample 1024 directions (fibonaci directions so they dont clump together)
// to approximate the 9 Spherical harmonic coefficients that will be used for ambient lighting based on sky
layout(local_size_x = 256) in; // 256 threads
layout(binding = 0) uniform samplerCube u_sky;
layout(std430, binding = 0) writeonly buffer SH { vec4 sh[9]; }; // 9 coefficients
shared vec3 partial[256][9];

const uint SAMPLES = 1024;
const float PI = 3.14159265f;

vec3 fibonacci(uint k) { // calcs evenly distributed samples of a sphere
	float z = 1.0 - 2.0 * (float(k) + 0.5) / float(SAMPLES);
	float r = sqrt(1.0 - z * z);
	float phi = float(k) * 2.39996323; // golden angle (fibonacci part of this)
	return vec3(r * cos(phi), r * sin(phi), z);
}

// cartesian real spherical harmonics
// polynomial is https://graphics.stanford.edu/papers/envmap/envmap.pdf page 2 btw
void sh_basis(vec3 n, out float p[9]) { 
	p[0] = 0.282095;
	p[1] = 0.488603 * n.y;
	p[2] = 0.488603 * n.z;
	p[3] = 0.488603 * n.x;
	p[4] = 1.092548 * n.x * n.y;
	p[5] = 1.092548 * n.y * n.z;
	p[6] = 0.315392 * (3.0 * n.z * n.z - 1.0);
	p[7] = 1.092548 * n.x * n.z;
	p[8] = 0.546274 * (n.x * n.x - n.y * n.y);
}


void main() {
	uint t = gl_LocalInvocationIndex;
	vec3 acc[9];
	for (int i = 0; i < 9; ++i) {
		acc[i] = vec3(0);
	}
	float p[9];
	for (uint k = t; k < SAMPLES; k += 256) {
		vec3 dir = fibonacci(k);
		vec3 light = min(texture(u_sky, dir).rgb, vec3(20.0)); // clamp the texture
		sh_basis(dir, p);
		for (int i = 0; i < 9; ++i) {
			acc[i] += light * p[i];
		}
	}
	for (int i = 0; i < 9; ++i) partial[t][i] = acc[i];
	barrier();
	// sync threads and get them all into the partial partial buffer
	for (uint s = 128; s > 0; s >>= 1) {
		if (t < s) for (int i = 0; i < 9; ++i) partial[t][i] += partial[t + s][i]; 
		barrier();
	}
	if (t == 0) {
		for (int i = 0; i < 9; ++i) sh[i] = vec4(partial[0][i] * (4.0 * PI / float(SAMPLES)), 0.0); // Monte Carlo weight because
		// integral (light * spherical harmonics) approx 1/n sum light * spherical harmonics x (4pi) <- that last term becasue 4pi is the total area of the sphere
	}
}