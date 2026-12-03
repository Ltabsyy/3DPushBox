#include "game.h"

#include <algorithm>
#include <cmath>

namespace game {

void Game::set_level(const Level* lv) {
    level = lv;
    reset();
}

void Game::reset() {
    if (!level) return;
    sim = initial_state(*level);
    phase = Phase::Idle;
    phase_t = 0.0f;
    fall_z = 0.0f;
    fall_vel = 0.0f;
    moves = 0;
    bridge_anim.resize(level->bridges.size());
    for (size_t i = 0; i < bridge_anim.size(); ++i)
        bridge_anim[i] = sim.bridge_active[i] ? 1.0f : 0.0f;
    button_press.assign(level->buttons.size(), 0.0f);
    roll_axis = {};
    roll_pivot = {};
    roll_block = sim.block;
    rolling_small = false;
    roll_small = 0;
}

bool Game::move(Dir d) {
    if (!level || phase != Phase::Idle) return false;
    roll_dir = d;
    if (sim.form == game::Form::Split) {
        int i = sim.active;
        roll_block = {sim.small[i].x, sim.small[i].y, 1, 1, 1};
        rolling_small = true;
        roll_small = i;
    } else {
        roll_block = sim.block;
        rolling_small = false;
        roll_small = 0;
    }
    RollGeom g = roll_geometry(roll_block, d);
    roll_pivot = g.pivot;
    roll_axis = g.dir;
    phase = Phase::Rolling;
    phase_t = 0.0f;
    ++moves;
    return true;
}

void Game::switch_piece() {
    if (!level) return;
    if (phase != Phase::Idle) return;
    if (sim.form != game::Form::Split) return;
    sim.active ^= 1;
}

void Game::finish_roll() {
    StepResult r = step(*level, sim, roll_dir);
    if (r.kind == StepKind::Win) {
        phase = Phase::Winning;
        phase_t = 0.0f;
    } else if (r.kind == StepKind::Fall) {
        phase = Phase::Falling;
        phase_t = 0.0f;
        fall_z = 0.0f;
        fall_vel = 0.0f;
        ++deaths;
        death_msg = 1.0f;
    } else {
        phase = Phase::Idle;
        phase_t = 0.0f;
    }
}

void Game::update(float dt) {
    if (!level) return;
    if (dt > 0.1f) dt = 0.1f;
    time += dt;
    if (death_msg > 0.0f) death_msg -= dt;

    for (size_t i = 0; i < bridge_anim.size(); ++i) {
        float target = sim.bridge_active[i] ? 1.0f : 0.0f;
        float speed = 4.5f * dt;
        if (bridge_anim[i] < target) bridge_anim[i] = std::min(target, bridge_anim[i] + speed);
        else if (bridge_anim[i] > target) bridge_anim[i] = std::max(target, bridge_anim[i] - speed);
    }

    for (size_t i = 0; i < button_press.size(); ++i) {
        float target = button_visual(int(i)) ? 1.0f : 0.0f;
        float k = 1.0f - std::exp(-14.0f * dt);
        button_press[i] += (target - button_press[i]) * k;
    }

    switch (phase) {
        case Phase::Rolling:
            phase_t += dt;
            if (phase_t >= roll_dur) {
                phase_t = roll_dur;
                finish_roll();
            }
            break;
        case Phase::Falling:
            phase_t += dt;
            fall_vel += 18.0f * dt;
            fall_z -= fall_vel * dt;
            if (phase_t > 0.95f) {
                reset();
            }
            break;
        case Phase::Winning:
            phase_t += dt;
            if (phase_t > 0.95f) {
                phase = Phase::Complete;
                phase_t = 0.0f;
            }
            break;
        default:
            break;
    }
}

float Game::roll_angle() const {
    if (phase != Phase::Rolling) return 0.0f;
    float t = core::clampf(phase_t / roll_dur, 0.0f, 1.0f);
    return core::smoothstep(t) * (core::kPi * 0.5f);
}

float Game::win_sink() const {
    if (phase == Phase::Complete) return -2.2f;
    if (phase != Phase::Winning) return 0.0f;
    float t = core::clampf(phase_t / 0.95f, 0.0f, 1.0f);
    return -core::smoothstep(t) * 2.2f;
}

bool Game::button_visual(int index) const {
    if (!level || index < 0 || index >= int(level->buttons.size())) return false;
    const ButtonDef& b = level->buttons[index];
    if (b.hard) {
        return sim.form == Form::Big && sim.block.standing() && sim.block.x == b.x &&
               sim.block.y == b.y;
    }
    if (sim.form == Form::Big) return sim.block.contains(b.x, b.y);
    for (const Small& s : sim.small)
        if (s.x == b.x && s.y == b.y) return true;
    return false;
}

}  // namespace game
