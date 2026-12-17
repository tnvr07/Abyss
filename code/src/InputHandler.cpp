#include "InputHandler.h"

#include "Renderer.h"

FrameInput InputHandler::poll(Renderer& renderer) {
    FrameInput in;
    // Drain the queue, but cap it so a flood of key repeats can't stall a frame.
    for (int i = 0; i < 32; ++i) {
        int k = renderer.pollKey();
        if (k == keys::None) break;
        if (k == keys::Resize) continue;
        if (k >= '1' && k <= '5') in.characterKey = k - '0';
        switch (k) {
            case 'a': case 'A': case keys::Left:  in.left = true; break;
            case 'd': case 'D': case keys::Right: in.right = true; break;
            case 's': case 'S': case keys::Down:  in.down = true; break;
            case ' ': case 'w': case 'W': case keys::Up: in.jump = true; break;
            case 'j': case 'J': in.attack = true; break;
            case 'k': case 'K': in.dash = true; break;
            case 'l': case 'L': in.knife = true; break;
            case 'h': case 'H': in.heal = true; break;
            case 'm': case 'M': in.map = true; break;
            case '\n': case '\r': case keys::Enter: in.confirm = true; break;
            case 'q': case 'Q': case keys::Escape: in.quit = true; break;
            default: break;
        }
    }
    return in;
}
