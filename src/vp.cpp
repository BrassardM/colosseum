#include "vp.h"
#include <glm/common.hpp>
#include <glm/ext/matrix_transform.hpp>
#include "wsim.h"

#define FLOOR_MAX_RADIUS 13.1f
#define FLOOR_MIN_RADIUS 7.2f
#define FLOOR_Y -0.65f

static glm::vec3 g_position; // max is 13.8 min is 6.3 floor is at -0.65
static glm::vec3 g_velocity;
static bool g_is_grounded;
static bool g_was_no_clip = true;
static glm::vec3 last_pos = { 7.5, FLOOR_Y, 0.0f };


void reset_positions()
{
    g_position = last_pos;
    g_velocity = {};
    g_is_grounded = true;
}

constexpr float JUMP_STRENGTH = 3.5f;
constexpr float EYE_HEIGHT = 0.7f;
constexpr float SPEED = 4.0f;
constexpr float NO_CLIP_SPEED = 10.0f;
constexpr float AIR_FRICTION = 0.05f;
constexpr float GRAVITY_ACCEL = 5.0f;

constexpr float STEER_RATE = 4.0f;

constexpr float LAND_RADIUS = 0.6f;
constexpr float LAND_STRENGTH = 0.07f;
constexpr float WALK_RADIUS = 0.2f;
constexpr float WALK_STRENGTH = 0.045f;
constexpr float WALK_NEXT_STEP = 0.8f;

// taken from quake btw
static void steer(const glm::vec3& push, float dt)
{
    glm::vec2 vel(g_velocity.x, g_velocity.z);
    glm::vec2 wish(push.x, push.z);

    float speed = glm::length(vel);
    if (speed < 0.001f || glm::length(wish) < 0.001f)
        return;

    glm::vec2 cur_dir = vel / speed;
    glm::vec2 wish_dir = glm::normalize(wish);

    float t = glm::clamp(STEER_RATE * dt, 0.0f, 1.0f);
    glm::vec2 blended = cur_dir + (wish_dir - cur_dir) * t;
    if (glm::length(blended) < 0.001f)
        return;

    glm::vec2 new_dir = glm::normalize(blended);
    g_velocity.x = new_dir.x * speed;
    g_velocity.z = new_dir.y * speed;
}


static void update_velocity(const glm::vec3& push, float delta_time) {
    if (g_is_grounded) {
        if (push.y > 0.0f) {
            g_velocity.y = JUMP_STRENGTH;
            g_is_grounded = false;
            return;
        }
        g_velocity.x = push.x * SPEED;
        g_velocity.z = push.z * SPEED;
    }
    else {
        steer(push, delta_time);
        g_velocity.y -= delta_time * GRAVITY_ACCEL;
    }
}

static void update_position(float delta_time) {
    g_position += g_velocity * delta_time;
    glm::vec2 flat(g_position.x, g_position.z);
    float r = glm::length(flat);
    float clamped = glm::clamp(r, FLOOR_MIN_RADIUS, FLOOR_MAX_RADIUS);
    flat *= clamped / r;
    g_position.x = flat.x;
    g_position.z = flat.y;
    if (g_position.y <= FLOOR_Y && !g_is_grounded) {
        g_is_grounded = true;
        g_velocity.y = 0.0f;
        add_water_poke(glm::vec2(g_position.x, g_position.z), LAND_RADIUS, LAND_STRENGTH);
    }
    if (g_is_grounded) {
        g_position.y = FLOOR_Y;
        float length = glm::length(g_position - last_pos);
        if (length >= WALK_NEXT_STEP) {
            last_pos = g_position;
            add_water_poke(glm::vec2(g_position.x, g_position.z), WALK_RADIUS, WALK_STRENGTH);
        }
    }
}

static glm::mat4 calc_matrix(const glm::vec2& orientation)
{
    float pitch = orientation.x;
    float yaw = orientation.y;

    glm::vec3 forward = {
        -std::cos(pitch) * std::sin(yaw),
         std::sin(pitch),
        -std::cos(pitch) * std::cos(yaw),
    };

    glm::vec3 position = g_position;
    position.y += EYE_HEIGHT;

    return glm::lookAt(position,
        position + forward,
        glm::vec3(0.0f, 1.0f, 0.0f));
}


glm::mat4 get_view(glm::vec3& push, glm::vec2& orientation, bool noclip, float delta_time)
{
    if (!noclip && g_was_no_clip) reset_positions();
    g_was_no_clip = noclip;
    orientation.x = glm::clamp(orientation.x, glm::radians(-89.0f), glm::radians(89.0f));
    if (noclip) {
        g_position += push * delta_time * NO_CLIP_SPEED;
        goto matrix_return;
    }
    update_velocity(push, delta_time);
    update_position(delta_time);
    
matrix_return:
    return calc_matrix(orientation);
}

glm::vec3 get_eye_position()
{
    glm::vec3 position = g_position;
    position.y += EYE_HEIGHT;
    return position;
}
