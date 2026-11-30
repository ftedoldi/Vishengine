#pragma once

class Time {
public:
    static void UpdateDeltaTime();

    static float GetDeltaTime();

private:
    static float _deltaTime;
    // Double precision: as a float, the absolute time is too coarse to measure a frame after some hours.
    static double _lastFrame;
};
