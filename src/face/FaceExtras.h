// What the faces wear, hold and have flying around them.
#pragma once

#include "face/Expression.h"
#include "hardware/DisplayManager.h"

// elapsed is the time since the expression began. Coordinates are those of FaceEngine::draw.
void drawFaceExtras(Canvas& c, Expression expression, uint32_t elapsed, int cx, int cy,
                    float scale);
