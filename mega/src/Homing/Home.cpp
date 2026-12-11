#include "Home.h"

#include "../Motion/Axes.h"
#include "../EndEffector/Gripper.h"
#include "../EndEffector/Door.h"
#include "../Config.h"

namespace revov {

namespace {
enum class HomePhase : uint8_t { Idle, MoveX5, WaitX5, MoveY0, WaitY0, MoveX0, WaitX0, WaitDoor };
HomePhase phase = HomePhase::Idle;
bool homingJustCompleted = false;
HomeSource pendingSource = HomeSource::NONE;
}

void home_all(HomeSource source) {
    if (phase != HomePhase::Idle) return;
    homingJustCompleted = false;
    pendingSource = source;
    phase = HomePhase::MoveX5;
}

void home_update() {
    if (phase == HomePhase::MoveX5) {
        ax_moveX(5);
        phase = HomePhase::WaitX5;
    } else if (phase == HomePhase::WaitX5 && !ax_xBusy()) {
        ax_moveY(0);
        phase = HomePhase::WaitY0;
    } else if (phase == HomePhase::WaitY0 && !ax_yBusy()) {
        ax_moveX(0);
        phase = HomePhase::WaitX0;
    } else if (phase == HomePhase::WaitX0 && !ax_xBusy()) {
        ax_zeroX();
        ax_zeroY();
        door_close();
        phase = HomePhase::WaitDoor;
    } else if (phase == HomePhase::WaitDoor && !door_isBusy()) {
        phase = HomePhase::Idle;
        homingJustCompleted = true;
        // READY is sent by ProtocolHandler::ph_checkHomingComplete()
        // Do NOT call pr_pulseReady() here - single source of truth
        pendingSource = HomeSource::NONE;
    }
}

bool home_isBusy() {
    return phase != HomePhase::Idle;
}

bool home_checkAndClearComplete(HomeSource expectedSource) {
    if (homingJustCompleted && pendingSource == expectedSource) {
        homingJustCompleted = false;
        pendingSource = HomeSource::NONE;
        return true;
    }
    return false;
}

}  // namespace revov