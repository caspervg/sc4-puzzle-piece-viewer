#include "camera_util.hpp"

namespace viewer {

Matrix BuildRotation(float yawDeg, float pitchDeg, bool swapOrder) {
    const Matrix ry = MatrixRotateY(DEG2RAD * yawDeg);
    const Matrix rx = MatrixRotateX(DEG2RAD * pitchDeg);
    return swapOrder ? MatrixMultiply(rx, ry) : MatrixMultiply(ry, rx);
}

} // namespace viewer
