
#include "detection_logic.hpp"

#include <cmath>

bool select_best_detection(
    const std::vector<Detection>& detections,
    float minimum_score,
    int number_of_classes,
    Detection& selected
) {
    if (number_of_classes <= 0 ||
        !std::isfinite(minimum_score)) {
        return false;
    }

    bool found = false;
    float best_score = minimum_score;

    for (const auto& detection : detections) {
        if (!std::isfinite(detection.score))
            continue;

        if (detection.category < 0 ||
            detection.category >= number_of_classes) {
            continue;
        }

        if (detection.score >= best_score) {
            best_score = detection.score;
            selected = detection;
            found = true;
        }
    }

    return found;
}

