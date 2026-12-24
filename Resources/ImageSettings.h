#pragma once

#include "Core/Reflection/Annotations.h"

#include <cstdint>

/**
 * \brief What becomes of the light that is brighter than a display can show.
 */
enum class ToneMapping : uint8_t {
    /**
     * \brief It is cut: every color is as it was computed, up to the brightest that can be shown.
     */
    None,

    /**
     * \brief It is rolled off: the colors stay as they are, but for the bright ones, which go to white little by little.
     */
    Neutral,
};

/**
 * \brief How the light of the scene becomes an image. It is read in every frame, and saved with the scene.
 */
struct ImageSettings {
    /**
     * \brief How much light the image takes, in stops: each one more doubles it.
     */
    VE_FIELD(.Tooltip = "How much light the image takes: each stop more doubles it", .Speed = 0.01f, .Min = -10.f, .Max = 10.f,
             .Format = "%.2f stops")
    float Exposure{0.f};

    VE_FIELD(.Label = "Tone mapping", .Tooltip = "What becomes of the light brighter than the display can show: cut, or rolled off towards white")
    ToneMapping Curve{ToneMapping::Neutral};
};
