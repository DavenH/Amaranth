#pragma once

// The host captures one axis after start notifications and supplies drag-start-relative deltas.
// A zero total extent is unsupported, as in the original Dragger. Constraints belong to layout.
class DraggerGesture {
public:
    struct Capture {
        int firstExtent {};
        int secondExtent {};
    };

    void begin(int firstExtent, int secondExtent) noexcept {
        capture = { firstExtent, secondExtent };
    }

    [[nodiscard]] float portion(int pixelDelta) const noexcept {
        return float(capture.firstExtent + pixelDelta) / float(capture.firstExtent + capture.secondExtent);
    }

private:
    Capture capture;
};
