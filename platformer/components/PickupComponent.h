#pragma once

// An oil drop. Touching it adds oil to the lantern and hides the drop until the player dies
struct PickupComponent {
    float oil = 25.0f;
    bool taken = false;     // picked up and hidden
};
