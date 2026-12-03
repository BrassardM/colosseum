# 4999 Colosseum
A real-time renderer written in C++ and OpenGL, built in one week. A colosseum floats near a black hole, with a glowing mushroom at its centre. The renderer combines deferred PBR lighting, a ray-marched black hole with gravitational lensing, a GPU water simulation, reflection probes, shadow mapping, ten million particles and a full post-processing chain (bloom, god rays, tonemapping, FXAA).

[Video link](https://youtu.be/C2bqZS4uJqk)

## Table of Contents
- [Context](#context)
- [Screenshots](#screenshots)
- [How to use](#how-to-use)
- [Architecture](#architecture)
- [Technical breakdown](#technical-breakdown)
## Context
The year is 4999 A.D., though the notion of a year was abandoned long ago, when the Divads arrived. They, like us, were carbon beings born from their ancestors, with a limited life expectancy. Unlike us, however, they were always born with empathy, and had a much more holistic view, not only of their own species but of all lifeforms. The Divads were not more intelligent than Humans, but their intrinsic sense for good kept them from dwelling on pointless conflicts, which allowed their technology to far exceed ours.

They first arrived on Earth on December 13, 2026, and they brought with them, as a gift and a peace offering, the seeds of their source of power: a mushroom native to their planet that could convert gravitational energy into matter. This source of energy eclipsed our own in every sense and would allow Humans, alongside their Divad counterparts, to thrive in harmony.

In 4000 A.D., Divads and Humans decided to leave Earth to let it heal from the environmental damage of the late 20th and early 21st centuries. Time was no longer counted in years, but in LightLeumas: the time light takes to travel one Leumas (approximately 10 quadrillion kilometres), a little over a thousand years. Nearly one LightLeuma has passed since their departure. Humans applied their agricultural expertise and found ways to grow the mushrooms brought by the Divads near-perpetually, generating energy that could be sent back to the planets near a black hole. They called these contraptions Colosseums, after the great Colosseum of Earth.

## Screenshots
![The black hole seen from inside the colosseum](screenshots/sky.png)
*The black hole seen through the colosseum's opening, acting as the scene's sun.*

<table>
  <tr>
    <td width="50%"><img src="screenshots/tonemapper.png" alt="Black hole"><br><em>The ray-marched black hole: gravitational lensing bends the accretion disk over and under the event horizon, and Doppler beaming makes one side brighter.</em></td>
    <td width="50%"><img src="screenshots/tree.png" alt="The mushroom"><br><em>The mushroom, with emissive veins, normal-mapped walls and coloured point lights.</em></td>
  </tr>
  <tr>
    <td><img src="screenshots/godrays.png" alt="God rays"><br><em>Screen-space god rays and bloom around the black hole.</em></td>
    <td><img src="screenshots/water.png" alt="Water simulation"><br><em>The height-field water simulation: ripples distort the planar reflection of the walls and lights.</em></td>
  </tr>
  <tr>
    <td><img src="screenshots/window_outside.png" alt="Windows from outside"><br><em>The windows from outside: Fresnel rim glow and a constellation in the sky.</em></td>
    <td><img src="screenshots/colosseum.png" alt="The colosseum floating in space"><br><em>The colosseum from outside: the mushroom at its centre, the water ring around it, and the starfield behind.</em></td>
  </tr>
  <tr>
    <td><img src="screenshots/10M_particles.png" alt="10 million particles"><br><em>10 million stateless particles falling from the mushroom, with the ImGui controls.</em></td>
    <td><img src="screenshots/debug_view.png" alt="G-buffer normal view"><br><em>Debug view of the G-buffer's world-space normals.</em></td>
    <td></td>
  </tr>
</table>

## How to use
Run `vcpkg install glm sfml glbinding` (requires vcpkg).

```
./
├── README.MD
├── imgui/                     ImGui library
├── ext/                       Window / app base (OpenGLApplication.hpp, utils)
├── models/                    .ply models (bowl, floor, hand, interior, mud, mushroom, windows)
├── textures/                  PBR textures (albedo, normal, roughness, AO, emission)
└── src/
    ├── TP.sln
    ├── Source files
    └── Vendor files (happly.h and stb_image.h)
```
Open `src/TP.sln` with Visual Studio, then build and run (if it doesn't work, add `$(SolutionDir)../` to the include directories).

## Architecture
### Code structure
The code, despite definitely needing a few refactors for generality, is a product of its time constraints. I had one week to do this, and it would have been unrealistic to make a general renderer that looks as nice as this one does now. Because of this, some portions of the code are contained in `main.cpp`. A lot of the APIs, like `shader.h` and `fb.h`, work on handles like the OpenGL API, while others, such as `vb.h`, `lights.h` and `object.h`, work a bit like the C standard library, where function calls change a hidden state (like `srand()` for example). Despite this, almost everything is in its proper section.

To follow the flow of the program, look in `main.cpp` at `init()` for the initialization, `drawFrame()` for the main loop, `onResize()` for the resizing of the framebuffers that depend on the screen size, and `onClose()` for the cleanup.

### INIT
1. The first thing done in the init is to load all the models CPU side. The project uses MDI rendering (multi-draw indirect), which means all mesh data must be contiguous in GPU memory. The upload function then uploads the stored CPU data to the GPU in a contiguous buffer, sets up the draw command buffers and model matrices, and frees the CPU data.
2. Loading all the programs comes next, in `reload_shaders()`. I always call `glDeleteProgram` first and initialize all programs to `0`, to avoid leaking programs and to never delete garbage.
3. I create all the framebuffers and VAOs. The most notable framebuffer is the bloom chain, a collection of downscaled framebuffers.
4. Next, I generate a 3D noise texture, which greatly reduces the amount of calculations needed later. I create, bind and destroy a compute shader that populates a monochromatic 3D image texture.
5. I bake a cubemap of the sky. The ray-marched black hole is very expensive, so to help lower-end PCs, the sky can be computed once instead of every frame: this removes the animation but increases performance greatly. (The cubemap is also used for other things, like spherical harmonics for lighting.)
6. I compute the spherical harmonics from the sky cubemap for ambient lighting later.
7. I upload the lights to the GPU in the form of an SSBO.
8. I create probes at certain positions and upload them as SSBOs, along with a collection of cubemap textures that each probe can sample from.
### MAIN LOOP
1. I initialize all of the UI, if drawing the UI is enabled.
2. Using `get_view()` from `vp.h`, depending on whether I'm in no-clip mode or not, I calculate the new camera position based on gravity and the collision bounds. The collision is really simple: it's just a ring that I can't escape from or get too close to the centre of. It's good enough to simulate actual collision and is much simpler; I could have done AABBs, but I did not. The function `get_view()` also generates impulses for the water sim. This is bad architecture, because `get_view()` then does more than it should, but because of time constraints and the water being added last, I kept it.
3. I update the water sim (which updates at 60 Hz).
4. Depending on whether I'm in no-clip mode or not, I update the hand that moves with the character. It has a breathing animation, and all of it is calculated in `main.cpp`; again, a tacked-on addition to make sure I had a `scale`, `translate` and `rotate` somewhere.
5. I render the G-buffer, which means I render all the opaque objects in ONE draw call using MDI. Here I write the albedo to the albedo target, the normal to the normal target, etc. The lighting step then combines these: this is deferred rendering.
6. I have a debug view that lets me view every layer if I want.
7. I create a mirror of the scene, with a clip distance for the mirror effect. (The face orientation must be changed, because a `scale.y` of -1 inverts the winding of the triangles.)
8. I render and light just the flipped version, which doesn't contain water.
9. I render the sky, lighting, water, windows and then particles, in that order. The particles are stateless, meaning their state is computed every frame from a hash of the ID each vertex gets.
10. A god ray pass, a bloom pass, the tonemapper pass and the FXAA pass finish off the main loop, with FXAA being toggleable.

## Technical breakdown
### Multi-draw indirect
#### Uploading to CPU RAM
I use `happly.h` to get data from the `.ply` meshes, from which I can extract the normals, vertex positions and UVs. In addition to this, I also need the tangent vectors for the normal maps later. I could also store the bitangent, but it's a really easy equation to compute. Tangents also store their handedness, which, if not stored, could cause bumps to go the wrong way in the normal maps.

#### Uploading to GPU
On the GPU, textures are stored as 3D images (texture arrays), so they only work if all images are the same size. With this, I can bind one image to get the albedo for every mesh, and one image to get the normals for every mesh. I create these 3D images and populate them. I also create a contiguous buffer on the GPU for the vertex data, which is stored in a VBO pointed to by the VAO of each pass (water / opaque / transparent). MDI requires a specific struct to describe each sub-command of the main draw command (to draw just one object): an index count, an instance count, a first index, which tells where this mesh's indices start in the EBO, a base vertex, which is added to every index so it points to this mesh's vertices in the shared VBO, and a base instance, which gives the shader a number identifying the mesh. That number is used to fetch the correct model matrix and the correct textures. To use MDI, you also need to bind your draw command buffer to `GL_DRAW_INDIRECT_BUFFER`.

#### Drawing
Drawing is the easy part once all of it is set up: just bind the textures, the matrices to the correct SSBO slot and the correct VAO, then call `glMultiDrawElementsIndirect`, and voilà, everything is drawn.

### G-buffer and lighting
#### G-buffer filling
I draw to all the different outputs. The only somewhat noteworthy one is the normal map, which has to be converted from tangent-space normals to world-space normals. I take the normals from the texture, which are stored between 0 and 1, and remap them to actual tangent-space vectors between -1 and 1. Then I build the TBN matrix (tangent, bitangent and normal). The bitangent is created in the vertex shader and is simply the cross product of the normal and the tangent, signed by the handedness. Multiplying by this matrix converts the normal to world space (a simple change of basis), and the result is then renormalized.

#### Lighting opaque meshes
The idea is quite simple: for every fragment, we ask two questions for every light. The first is how much light is coming onto the surface and from where, which is calculated in `light_incoming` in `lighting.glsl`: that's the radiance and the light direction. The second is how much of it bounces towards the camera.

Radiance is the standard part to calculate: for the sun, it's simply the colour times the brightness, and for point lights, the attenuation is based on `1 - distance / radius`. Spot lights have an implementation but are unused, so I won't go over them, but they just add an opening angle and a cutoff angle (inner and outer).

The BRDF is the meat and potatoes of the lighting pass: it determines how much light actually bounces to the camera. It splits light into diffuse and specular.

For the diffuse part, it takes the albedo and divides it by pi, which is the energy normalization term for Lambertian surfaces. Without it, the surface would reflect more energy than it receives, which is not physically accurate. The diffuse part is also weighted by Fresnel, which describes how much light a surface reflects depending on whether you are looking at it from a grazing angle or not (this is why the edge of water looks like a mirror).

For the specular term, we use the Cook-Torrance microfacet model. The surface is treated as a collection of tiny mirror-like facets, and only those oriented along the half vector between the light and the camera reflect light toward the viewer. The GGX distribution gives the proportion of facets aligned with this half vector (which depends on roughness), the Fresnel term (Schlick's approximation) gives how much light each facet reflects depending on the viewing angle, and the Smith geometry term accounts for facets shadowed or hidden by their neighbours. Combined and normalized, these give the specular reflection (a well-known equation in physically based rendering that I 100% did NOT invent).

### Sky
The idea behind the sky is the same everywhere: we compute the direction of a ray from the near and far planes, going through the pixel (like a light ray), and with that ray we calculate a combination of the different elements described below. Keep in mind that the ray can also be bent by the black hole along the way.

The main difficulty is getting all the different fragment shaders to agree with each other on where things are in the sky.
#### Stars
The first part of the sky is the many stars that fill it. The idea behind the stars is quite simple: a hash function deterministically decides where there is and isn't a star. Because stars aren't just a single pixel, we split the sky into 3D cells. For every cell, we check whether it or its neighbours have a star, and depending on that, we draw a circle. A hash positions a star within its cell, so all the fragments looking at that cell get the same position for the star's centre. Using a Gaussian for the glow, and a flicker driven by time and a hash (which also decides whether that star can flicker at all), we get the colour of the specific pixel. The hash also determines the brightness, and the colour based on a temperature.

#### Nebula & Background
Using the prebaked 3D noise, we can layer the noise over itself a few times to create more detailed noise, a technique known as fractal Brownian motion (FBM). The number of octaves defines how many layers are added to increase the detail. This is used pretty much everywhere.

Since a nebula is a volume, it is rendered with a ray march. For each pixel, the ray is advanced in a fixed number of steps (24) through a shell around the viewer. At each step:
- the FBM noise gives a value, and a `smoothstep` cut-off turns it into a density, so only the denser parts of the noise become gas and the rest stays empty space;
- the gas emits light, with a colour picked between two blues by another noise lookup;
- the gas also absorbs light: the transmittance is reduced following the Beer-Lambert law (`exp(-density × absorption × step)`).

The background reuses FBM to make different patches of the sky slight variations of dark blue.

#### Galaxies & Constellations
The galaxies and constellations are predefined, not randomly generated like the stars.

Galaxies are drawn on a plane tangent to the sky at their centre direction: we build 2D coordinates around that direction, then rotate and squash them to fake the galaxy's tilt. The arms come from a spiral swirl that turns slowly with time, and the dust and clumps along them come from FBM, as before.

Constellations are defined as a list of star points and a list of index pairs saying which stars are joined. For each line, a fragment computes its distance to the segment between the two stars and uses a Gaussian of that distance, so the line fades softly at its edges instead of being cut off sharply.

#### Shooting stars
There are actually only 8 shooting stars, which keep getting moved around based on the hash of a time slot. Time divided by the length of a shot is split into a slot (the whole part) and a local progress (the fractional part). Every shooting star has a tail and travels along an arc.

#### Black hole
The black hole is at the position of the sun (in the scene, it acts as the sun). A ray passes through the black hole before anything else, and the result contains the light gathered, a new direction, how much is covered by the accretion disk (transmittance) and whether the ray was captured by the black hole, in which case nothing behind it can show. It's very heavy to compute, so there is a bound: if a fragment isn't looking at the black hole, it doesn't run the simulation.

The idea is to step a ray through the black hole. The ray starts where it enters the black hole's bounding sphere, pushed slightly forward by a random jitter per pixel to hide banding from the steps. If the ray gets within a radius of 1.0 of the centre (the event horizon), it is captured; if it leaves the sphere, the march stops. Each step advances the ray by a length `dt`.

At each step, we first check the accretion disk. The disk is a tilted, flat ring, so for the current point we measure two distances: its height above or below the disk plane, and its radius within that plane. The disk only exists between an inner and an outer radius (a ring with a hole around the black hole), and its thickness grows with the radius, so it flares outward. Because the disk is thin, big steps could jump right over it, so when the ray is inside the ring and close to the disk plane, `dt` is reduced: medium steps near the disk, and very small steps inside it. This keeps the disk detailed without paying for small steps everywhere else.

To get the wispy thickness, we reuse the FBM values computed for the disk pattern. The fine noise is turned into two kinds of texture: soft clouds (a `smoothstep` of the noise) and thin strands (the noise folded around its middle value, so only narrow bands near 0.5 stay bright), which are blended together. The coarse noise gives the clumps, the larger dense and empty regions of the disk.

The thickness itself varies with the clumps: denser regions of the disk are puffier. The disk's middle plane is also pushed up or down by the noise, so instead of being perfectly flat, the gas lifts into wisps above and below it. The vertical profile is a Gaussian around that displaced plane, plus a slower exponential tail that leaves faint wisps further away from the disk.

The final density is the product of three parts: a radial falloff (the disk fades in at its inner edge and out at its outer edge), the vertical profile, and the clumps and strands texture. That density is then used like the nebula's: the gas emits light depending on its temperature, which is highest near the inner edge, and absorbs the light behind it following the Beer-Lambert law.

A fun note is that Kepler's orbital speed is used twice: its angular form decides where we sample the FBM (the inner gas orbits faster than the outer gas, which shears the pattern into spirals), and its linear form, through the Doppler effect, decides the colour and brightness of the accretion disk (the side moving toward the camera looks hotter and much brighter than the side moving away).

We then add a halo around the disk. Like the disk, it flares out (it gets thicker with the radius), it fades in and out between an inner and an outer radius, and it slowly spins. Its density comes from FBM with a `smoothstep` cut-off, which makes it patchy. The halo is brighter close to the black hole, and like the rest of the gas, it emits light and absorbs what is behind it.

At the end of each step, the ray is bent toward the centre. The acceleration is `-1.5 × |h|² × p / r⁵`, where `p` is the position, `r` its distance to the centre and `h = p × v` the ray's angular momentum around the black hole. This is the equation of light orbits around a non-rotating (Schwarzschild) black hole, written in a simple Newtonian-like form. Rays that pass close to the centre are bent much more than distant ones, which produces the gravitational lensing.

### Shadows
Shadows use a standard shadow map. The scene is first rendered from the sun's point of view into a framebuffer that only records depth: for every texel, how far the nearest surface is from the light.

During lighting, each point is transformed with the light's view-projection matrix to find where it lands in that depth texture. If its own depth is greater than the stored depth, something closer to the sun is blocking it, so it is in shadow. The comparison is done by the hardware through a `sampler2DShadow`, and four offset samples are averaged (PCF) to soften the edges. A small offset along the surface normal removes shadow acne.

### Global Illumination with Probes
Reflections come from probes: at startup, the scene is rendered into a cubemap from a few capture points. A cubemap only knows what the scene looks like from its own capture point, though, so sampling it directly with the reflection direction would give reflections that slide and don't line up with the objects when the surface is far from the probe.

To fix this, we use parallax correction. We assume the room is a sphere (each probe has its own proxy sphere, with its own centre and radius, which doesn't have to be the capture point). From the shaded point, we follow the reflection direction until it hits that sphere, then sample the cubemap in the direction from the probe's capture point to that hit point. This gives each surface a reflection that matches its actual position in the room.

Each probe also has a radius of influence. Nearby probes are blended together with weights based on the distance to each one, and the cubemap mip level is chosen from the roughness, so rougher surfaces get blurrier reflections.

#### Water & Windows
The water is rendered and treated as a flat reflective object. Its height variations come from a texture generated in a compute shader that solves the wave equation: each cell checks the height of its neighbours and is pulled toward their average, which makes ripples spread across the surface.

Water and windows are both forward rendered: they are drawn after the deferred lighting pass, directly into the lit HDR image, and depth-tested against the G-buffer's depth so they are correctly hidden behind opaque objects. This is needed because the G-buffer can only store one surface per pixel, so transparent or blended surfaces cannot go through it. The windows are drawn with additive blending: a Fresnel rim glows at grazing angles, and a glow appears where the windows intersect other geometry, found by comparing their depth with a copy of the scene's depth.

### Post Processing
#### Bloom
Bloom uses the downsample/upsample filters from *Next Generation Post Processing in Call of Duty: Advanced Warfare*, presented by Jorge Jimenez at SIGGRAPH 2014. The HDR image is progressively downscaled through a chain of smaller textures using a 13-tap filter (a tap is one texture read), then upscaled back with a 3×3 tent filter, each level adding its blur to the one above. This gives a wide, smooth glow around bright areas at a low cost, without visible blocky artifacts. The result is blended with the image according to the bloom strength.

#### God rays
God rays are done in screen space. For each pixel, we sample the image along a line toward the sun's position on screen, accumulating light with a decay at each step. Only sky pixels (where the depth buffer is empty) brighter than a threshold contribute, so geometry blocks the rays and creates the light shafts. The effect fades out as the sun moves away from the centre of the screen.

#### Tonemapper
The HDR colours are first adjusted for white balance (colour temperature) and exposure, then remapped to the displayable range using one of four modes: Reinhard, ACES, Hable (Uncharted 2), or none.

#### FXAA
FXAA (Fast Approximate Anti-Aliasing) is a technique created by Timothy Lottes at NVIDIA. It compares the luma (perceived brightness) of each pixel with its neighbours to detect edges, then blurs along those edges to smooth out the jagged steps. It is very cheap, since it runs as a single full-screen pass on the final image.
