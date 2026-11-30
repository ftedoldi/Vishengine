#include "Time.h"

#include "GLFW/glfw3.h"

float Time::_deltaTime{0.f};
double Time::_lastFrame{0.0};

float Time::GetDeltaTime(){
    return _deltaTime;
}

void Time::UpdateDeltaTime(){
    const double currentTime{glfwGetTime()};
    _deltaTime = static_cast<float>(currentTime - _lastFrame);
    _lastFrame = currentTime;
}
