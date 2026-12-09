
#include <gtest/gtest.h>

#include "detection_logic.hpp"

#include <vector>
#include <limits>

class DetectionLogicTest : public ::testing::Test {
protected:
    Detection selected{0.0f, -1, {0, 0, 0, 0}};

    const float threshold = 0.25f;
    const int number_of_classes = 18;

    Detection createDetection(
        float score,
        int category,
        int x1 = 10,
        int y1 = 20,
        int x2 = 100,
        int y2 = 120
    ) {
        return {
            score,
            category,
            {x1, y1, x2, y2}
        };
    }
};

// Teste 1: identifica a detecção com maior confiança.
TEST_F(DetectionLogicTest, SelectsHighestConfidence) {
    std::vector<Detection> detections = {
        createDetection(0.40f, 1),
        createDetection(0.90f, 2),
        createDetection(0.60f, 3)
    };

    EXPECT_TRUE(select_best_detection(
        detections, threshold, number_of_classes, selected
    ));

    EXPECT_FLOAT_EQ(selected.score, 0.90f);
    EXPECT_EQ(selected.category, 2);
}

// Teste 2: rejeita detecções abaixo da confiança mínima.
TEST_F(DetectionLogicTest, RejectsLowConfidence) {
    std::vector<Detection> detections = {
        createDetection(0.10f, 1),
        createDetection(0.20f, 2)
    };

    EXPECT_FALSE(select_best_detection(
        detections, threshold, number_of_classes, selected
    ));
}

// Teste 3: aceita confiança exatamente igual ao limite.
TEST_F(DetectionLogicTest, AcceptsConfidenceAtThreshold) {
    std::vector<Detection> detections = {
        createDetection(0.25f, 4)
    };

    EXPECT_TRUE(select_best_detection(
        detections, threshold, number_of_classes, selected
    ));

    EXPECT_FLOAT_EQ(selected.score, 0.25f);
}

// Teste 4: identifica a detecção quando existe apenas uma.
TEST_F(DetectionLogicTest, HandlesSingleDetection) {
    std::vector<Detection> detections = {
        createDetection(0.80f, 5)
    };

    EXPECT_TRUE(select_best_detection(
        detections, threshold, number_of_classes, selected
    ));

    EXPECT_EQ(selected.category, 5);
}

// Teste 5: retorna falso quando a lista está vazia.
TEST_F(DetectionLogicTest, HandlesEmptyDetectionList) {
    std::vector<Detection> detections;

    EXPECT_FALSE(select_best_detection(
        detections, threshold, number_of_classes, selected
    ));
}

// Teste 6: ignora categorias negativas.
TEST_F(DetectionLogicTest, RejectsNegativeCategory) {
    std::vector<Detection> detections = {
        createDetection(0.95f, -1),
        createDetection(0.70f, 2)
    };

    EXPECT_TRUE(select_best_detection(
        detections, threshold, number_of_classes, selected
    ));

    EXPECT_EQ(selected.category, 2);
}

// Teste 7: ignora categorias fora do intervalo permitido.
TEST_F(DetectionLogicTest, RejectsCategoryOutOfRange) {
    std::vector<Detection> detections = {
        createDetection(0.95f, 18),
        createDetection(0.70f, 3)
    };

    EXPECT_TRUE(select_best_detection(
        detections, threshold, number_of_classes, selected
    ));

    EXPECT_EQ(selected.category, 3);
}

// Teste 8: preserva as coordenadas da detecção selecionada.
TEST_F(DetectionLogicTest, PreservesBoundingBox) {
    std::vector<Detection> detections = {
        createDetection(0.85f, 6, 15, 25, 200, 220)
    };

    EXPECT_TRUE(select_best_detection(
        detections, threshold, number_of_classes, selected
    ));

    EXPECT_EQ(selected.box[0], 15);
    EXPECT_EQ(selected.box[1], 25);
    EXPECT_EQ(selected.box[2], 200);
    EXPECT_EQ(selected.box[3], 220);
}

// Teste 9: ignora pontuações NaN.
TEST_F(DetectionLogicTest, RejectsNaNConfidence) {
    std::vector<Detection> detections = {
        createDetection(
            std::numeric_limits<float>::quiet_NaN(), 1
        ),
        createDetection(0.75f, 2)
    };

    EXPECT_TRUE(select_best_detection(
        detections, threshold, number_of_classes, selected
    ));

    EXPECT_EQ(selected.category, 2);
}

// Teste 10: rejeita quantidade inválida de classes.
TEST_F(DetectionLogicTest, RejectsInvalidNumberOfClasses) {
    std::vector<Detection> detections = {
        createDetection(0.90f, 1)
    };

    EXPECT_FALSE(select_best_detection(
        detections, threshold, 0, selected
    ));
}

