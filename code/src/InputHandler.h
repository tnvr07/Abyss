#pragma once

class Renderer;

// Everything the player pressed during one frame.
struct FrameInput {
    bool left = false, right = false, down = false;
    bool jump = false, attack = false, dash = false;
    bool knife = false, heal = false, map = false;
    bool confirm = false, quit = false;
    int characterKey = 0;  // 1..5 on the title screen
};

// Reads every key waiting in the terminal without blocking, so the game loop
// keeps its steady rate, and turns raw keys into game actions.
class InputHandler {
public:
    FrameInput poll(Renderer& renderer);
};
