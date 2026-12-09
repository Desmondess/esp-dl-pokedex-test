
#ifndef DETECTION_LOGIC_HPP
#define DETECTION_LOGIC_HPP

#include <vector>

struct Detection {
    float score;
    int category;
    int box[4];
};

// Retorna a melhor detecção válida que atinge
// a confiança mínima especificada.
bool select_best_detection(
    const std::vector<Detection>& detections,
    float minimum_score,
    int number_of_classes,
    Detection& selected
);

#endif

