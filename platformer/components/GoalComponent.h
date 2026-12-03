#pragma once

// The Great Beacon. Pressing E at it lights it, and the game is won a moment later
struct GoalComponent {
    int framesSinceLit = -1;    // -1 = not lit yet
};