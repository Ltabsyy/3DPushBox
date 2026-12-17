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
    entry = false;
    entry_t = 0.0f;
    split_fx_t = 0.0f;
    soul_frame_t = 0.0f;
    fall_z = 0.0f;
    fall_wood = false;
    fall_small = -1;
    fall_dir = Dir::PlusX;
    fall_vel = 0.0f;
    moves = 0;
    bridge_anim.resize(level->bridges.size());
    for (size_t i = 0; i < bridge_anim.size(); ++i)
        bridge_anim[i] = sim.bridge_active[i] ? 1.0f : 0.0f;
    bridge_flash.assign(level->bridges.size(), 0.0f);
    bridge_flash_color.assign(level->bridges.size(), 0);
    button_press.assign(level->buttons.size(), 0.0f);
    roll_axis = {};
    roll_pivot = {};
    roll_block = sim.block;
    clear_small_rolls();
}

void Game::clear_small_rolls() {
    for (SmallRoll& sr : small_rolls) sr = SmallRoll{};
}

bool Game::move(Dir d) {
    if (!level || entry || split_fx_t > 0.0f) return false;
    if (sim.form == game::Form::Split) {
        if (phase == Phase::Falling || phase == Phase::Winning || phase == Phase::Complete)
            return false;
        const int i = sim.active;
        SmallRoll& sr = small_rolls[i];
        if (sr.active) return false;
        sr.active = true;
        sr.t = 0.0f;
        sr.dur = roll_dur;
        sr.dir = d;
        sr.from = {sim.small[i].x, sim.small[i].y, 1, 1, 1};
        RollGeom g = roll_geometry(sr.from, d);
        sr.pivot = g.pivot;
        sr.axis = g.dir;
        phase = Phase::Rolling;
        phase_t = 0.0f;
        ++moves;
        return true;
    }
    if (phase != Phase::Idle) return false;
    roll_dir = d;
    roll_block = sim.block;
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
    if (entry || split_fx_t > 0.0f) return;
    if (sim.form != game::Form::Split) return;
    if (phase == Phase::Falling || phase == Phase::Winning || phase == Phase::Complete) return;
    sim.active ^= 1;
    soul_frame_t = 0.55f;
}

void Game::start_entry() {
    if (!level) return;
    entry = true;
    entry_t = 0.0f;
    split_fx_t = 0.0f;
    soul_frame_t = 0.0f;
    clear_small_rolls();
    phase = Phase::Idle;
    phase_t = 0.0f;
    bridge_anim.assign(level->bridges.size(), 0.0f);
}

void Game::skip_entry() {
    if (!level) return;
    entry = false;
    entry_t = kEntryMap + kEntryBridge + kEntryDrop + kEntrySettle;
    for (size_t i = 0; i < bridge_anim.size(); ++i)
        bridge_anim[i] = sim.bridge_active[i] ? 1.0f : 0.0f;
}

float Game::tile_lift(int x, int y) const {
    if (!entry || entry_t >= kEntryMap) return 0.0f;
    float span = float(std::max(1, (level ? level->w + level->h : 2)));
    float delay = 0.30f * float(x + y) / span;
    float denom = std::max(0.05f, kEntryMap - delay);
    float p = core::smoothstep((entry_t - delay) / denom);
    return -(1.0f - p) * 3.0f;
}

bool Game::entry_box_visible() const {
    if (!entry) return true;
    return entry_t >= kEntryMap;
}

float Game::entry_box_z() const {
    if (!entry) return 0.0f;
    const float drop_start = kEntryMap;
    if (entry_t < drop_start) return 3.6f;
    const float drop_end = drop_start + kEntryDrop;
    if (entry_t < drop_end) {
        float p = core::smoothstep((entry_t - drop_start) / kEntryDrop);
        return (1.0f - p) * 3.6f;
    }
    float u = entry_t - drop_end;
    return std::abs(std::sin(u * 26.0f)) * std::exp(-u * 10.0f) * 0.07f;
}

void Game::finish_roll() {
    SimState before = sim;
    StepResult r = step(*level, sim, roll_dir);
    if (r.split) {
        split_from_block = rolled_block(before.block, roll_dir);
        split_fx_t = kSplitFx;
        soul_frame_t = 0.0f;
    }

    flash_step_buttons(r);

    if (r.kind == StepKind::Win) {
        phase = Phase::Winning;
        phase_t = 0.0f;
    } else if (r.kind == StepKind::Fall) {
        phase = Phase::Falling;
        phase_t = 0.0f;
        fall_z = 0.0f;
        fall_vel = 0.0f;
        fall_wood = r.broke_wood;
        fall_small = r.fall_small;
        fall_dir = r.fall_dir;
    } else {
        phase = Phase::Idle;
        phase_t = 0.0f;
    }
}

void Game::flash_step_buttons(const StepResult& r) {
    // 按钮触发的红绿反馈：展开绿、收回/锁死红，闪烁位置在对应桥面/虚空。
    for (int bi : r.buttons) {
        if (bi < 0 || bi >= int(level->buttons.size())) continue;
        const ButtonDef& b = level->buttons[size_t(bi)];
        for (const ButtonLink& link : b.links) {
            int k = link.bridge;
            if (k < 0 || k >= int(bridge_flash.size())) continue;
            bool green = false;
            if (!sim.bridge_locked[size_t(k)]) {
                switch (link.action) {
                    case ButtonLink::Open:
                    case ButtonLink::LockOpen: green = true; break;
                    case ButtonLink::Close:
                    case ButtonLink::LockClosed: green = false; break;
                    default: green = sim.bridge_active[size_t(k)] != 0; break;
                }
            }
            bridge_flash[size_t(k)] = 0.55f;
            bridge_flash_color[size_t(k)] =
                green ? core::rgba(92, 255, 164) : core::rgba(255, 62, 52);
        }
    }
}

void Game::finish_small_roll(int index) {
    if (!level || index < 0 || index >= 2) return;
    const SmallRoll done = small_rolls[index];
    small_rolls[index].active = false;
    const int desired_active = sim.active;
    sim.active = index;
    StepResult r = step(*level, sim, done.dir);
    flash_step_buttons(r);

    if (r.kind == StepKind::Fall) {
        clear_small_rolls();
        phase = Phase::Falling;
        phase_t = 0.0f;
        fall_z = 0.0f;
        fall_vel = 0.0f;
        fall_wood = false;
        fall_small = r.fall_small;
        fall_dir = r.fall_dir;
        return;
    }
    if (r.kind == StepKind::Win) {
        clear_small_rolls();
        phase = Phase::Winning;
        phase_t = 0.0f;
        return;
    }
    if (sim.form == Form::Big) {
        // 两个小方块合并成大方块；尚未完成的另一段翻滚动画作废。
        clear_small_rolls();
        phase = Phase::Idle;
        phase_t = 0.0f;
        return;
    }
    sim.active = desired_active;
    const bool any_rolling = small_rolls[0].active || small_rolls[1].active;
    phase = any_rolling ? Phase::Rolling : Phase::Idle;
    phase_t = 0.0f;
}

void Game::update(float dt) {
    if (!level) return;
    if (dt > 0.1f) dt = 0.1f;
    time += dt;
    for (float& f : bridge_flash) f = std::max(0.0f, f - dt);
    if (split_fx_t > 0.0f) {
        split_fx_t -= dt;
        if (split_fx_t <= 0.0f) {
            split_fx_t = 0.0f;
            soul_frame_t = 0.55f;
        }
    }
    if (soul_frame_t > 0.0f) soul_frame_t = std::max(0.0f, soul_frame_t - dt);

    if (entry) {
        entry_t += dt;
        const float map_end = kEntryMap;
        const float bridge_end = kEntryMap + kEntryBridge;
        for (size_t i = 0; i < bridge_anim.size(); ++i) {
            float target = 0.0f;
            if (entry_t >= map_end && sim.bridge_active[i]) {
                target = core::smoothstep((entry_t - map_end) / kEntryBridge);
                if (entry_t >= bridge_end) target = 1.0f;
            }
            bridge_anim[i] = target;
        }
        const float drop_end = kEntryMap + kEntryDrop;
        if (entry_t >= std::max(bridge_end, drop_end) + kEntrySettle) {
            entry = false;
            for (size_t i = 0; i < bridge_anim.size(); ++i)
                bridge_anim[i] = sim.bridge_active[i] ? 1.0f : 0.0f;
        }
        return;
    }

    for (size_t i = 0; i < bridge_anim.size(); ++i) {
        float target = sim.bridge_active[i] ? 1.0f : 0.0f;
        float speed = (phase == Phase::Falling ? 12.0f : 4.5f) * dt;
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
            if (sim.form == Form::Split) {
                for (int i = 0; i < 2; ++i) {
                    if (!small_rolls[i].active) continue;
                    small_rolls[i].t += dt;
                    if (small_rolls[i].t >= small_rolls[i].dur) {
                        small_rolls[i].t = small_rolls[i].dur;
                        finish_small_roll(i);
                        if (phase != Phase::Rolling || sim.form != Form::Split) break;
                    }
                }
                if (phase == Phase::Rolling) {
                    bool any = small_rolls[0].active || small_rolls[1].active;
                    if (!any) {
                        phase = Phase::Idle;
                        phase_t = 0.0f;
                    }
                }
            } else {
                phase_t += dt;
                if (phase_t >= roll_dur) {
                    phase_t = roll_dur;
                    finish_roll();
                }
            }
            break;
        case Phase::Falling:
            phase_t += dt;
            fall_vel += 18.0f * dt;
            fall_z -= fall_vel * dt;
            if (phase_t > 1.15f) {
                reset();
                start_entry();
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
