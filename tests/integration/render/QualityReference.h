#pragma once

#include <QImage>
#include <QRectF>
#include <QSize>

#include <array>
#include <cstdint>
#include <vector>

namespace gs::render::quality {

struct Nv12Picture {
    int width = 0;
    int height = 0;
    std::vector<std::uint8_t> luma;
    std::vector<std::uint8_t> chroma;
};

enum class Filter { Bilinear, Box, CatmullRom };

struct Comparison {
    double rgbPsnr = 0.0;
    double lumaPsnr = 0.0;
    double bilinearRgbPsnr = 0.0;
    double bilinearLumaPsnr = 0.0;
    double flatStd = 0.0;
    bool flatMeasured = false;
    int comparedPixels = 0;
};

[[nodiscard]] QRectF flatFieldSource();

[[nodiscard]] Nv12Picture makeTestPicture(int width, int height);

[[nodiscard]] Comparison compare(const QImage& grab, const Nv12Picture& picture, const QRectF& content,
                                 const QRectF& crop, Filter filter);

[[nodiscard]] QImage simulate(const Nv12Picture& picture, const QRectF& content, const QRectF& crop, QSize size,
                              Filter filter);

}
