#include "QualityReference.h"

#include <gs/media/ColorMatrix.h>

extern "C" {
#include <libavutil/frame.h>
}

#include <QColor>
#include <QFont>
#include <QPainter>

#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>

namespace gs::render::quality {

namespace {

constexpr double kZonePlate = 0.0035;
constexpr int kMargin = 4;

std::uint8_t toByte(double value)
{
    return static_cast<std::uint8_t>(std::lround(std::clamp(value, 0.0, 255.0)));
}

struct Plane {
    int width = 0;
    int height = 0;
    int stride = 1;
    const std::uint8_t* data = nullptr;
};

double texelAt(const Plane& plane, int x, int y)
{
    const int cx = std::clamp(x, 0, plane.width - 1);
    const int cy = std::clamp(y, 0, plane.height - 1);
    const std::ptrdiff_t index =
        (static_cast<std::ptrdiff_t>(cy) * plane.width + cx) * plane.stride;
    return static_cast<double>(plane.data[index]);
}

double bilinear(const Plane& plane, double x, double y)
{
    const double positionX = x - 0.5;
    const double positionY = y - 0.5;
    const int x0 = static_cast<int>(std::floor(positionX));
    const int y0 = static_cast<int>(std::floor(positionY));
    const double tx = positionX - static_cast<double>(x0);
    const double ty = positionY - static_cast<double>(y0);
    const double top = texelAt(plane, x0, y0) * (1.0 - tx) +
                       texelAt(plane, x0 + 1, y0) * tx;
    const double bottom = texelAt(plane, x0, y0 + 1) * (1.0 - tx) +
                          texelAt(plane, x0 + 1, y0 + 1) * tx;
    return top * (1.0 - ty) + bottom * ty;
}

double box(const Plane& plane, double x, double y, double footprintX, double footprintY)
{
    const double left = std::max(0.0, x - 0.5 * footprintX);
    const double right = std::min(static_cast<double>(plane.width), x + 0.5 * footprintX);
    const double top = std::max(0.0, y - 0.5 * footprintY);
    const double bottom = std::min(static_cast<double>(plane.height), y + 0.5 * footprintY);
    if (right <= left || bottom <= top) {
        return bilinear(plane, x, y);
    }
    double total = 0.0;
    const int firstRow = static_cast<int>(std::floor(top));
    const int firstColumn = static_cast<int>(std::floor(left));
    for (int row = firstRow; static_cast<double>(row) < bottom; ++row) {
        const double rowWeight = std::min(bottom, static_cast<double>(row + 1)) -
                                 std::max(top, static_cast<double>(row));
        if (rowWeight <= 0.0) {
            continue;
        }
        for (int column = firstColumn; static_cast<double>(column) < right; ++column) {
            const double columnWeight = std::min(right, static_cast<double>(column + 1)) -
                                        std::max(left, static_cast<double>(column));
            if (columnWeight <= 0.0) {
                continue;
            }
            total += texelAt(plane, column, row) * columnWeight * rowWeight;
        }
    }
    return total / ((right - left) * (bottom - top));
}

std::array<double, 4> cubicWeights(double fraction)
{
    std::array<double, 4> weights{};
    weights[0] = fraction * (-0.5 + fraction * (1.0 - 0.5 * fraction));
    weights[1] = 1.0 + fraction * fraction * (-2.5 + 1.5 * fraction);
    weights[2] = fraction * (0.5 + fraction * (2.0 - 1.5 * fraction));
    weights[3] = fraction * fraction * (-0.5 + 0.5 * fraction);
    return weights;
}

double cubic(const Plane& plane, double x, double y)
{
    const double positionX = x - 0.5;
    const double positionY = y - 0.5;
    const int firstX = static_cast<int>(std::floor(positionX));
    const int firstY = static_cast<int>(std::floor(positionY));
    const std::array<double, 4> weightsX = cubicWeights(positionX - static_cast<double>(firstX));
    const std::array<double, 4> weightsY = cubicWeights(positionY - static_cast<double>(firstY));
    double total = 0.0;
    for (int row = 0; row < 4; ++row) {
        for (int column = 0; column < 4; ++column) {
            const double tap = texelAt(plane, firstX - 1 + column, firstY - 1 + row);
            total += tap * weightsX[column] * weightsY[row];
        }
    }
    return total;
}

double sample(const Plane& plane, double x, double y, double footprintX, double footprintY,
              Filter filter)
{
    switch (filter) {
    case Filter::Box:
        return box(plane, x, y, footprintX, footprintY);
    case Filter::CatmullRom:
        return cubic(plane, x, y);
    case Filter::Bilinear:
        break;
    }
    return bilinear(plane, x, y);
}

std::array<double, 3> colorAt(const Nv12Picture& picture, const Plane* planes, double u, double v,
                              double footprintX, double footprintY, Filter filter,
                              const media::ColorMatrix& matrix)
{
    const double chromaScaleX =
        static_cast<double>(planes[1].width) / static_cast<double>(picture.width);
    const double chromaScaleY =
        static_cast<double>(planes[1].height) / static_cast<double>(picture.height);
    const double luma =
        sample(planes[0], u * picture.width, v * picture.height, footprintX, footprintY, filter);
    const double cb = sample(planes[1], u * static_cast<double>(planes[1].width),
                             v * static_cast<double>(planes[1].height), footprintX * chromaScaleX,
                             footprintY * chromaScaleY, filter);
    const double cr = sample(planes[2], u * static_cast<double>(planes[2].width),
                             v * static_cast<double>(planes[2].height), footprintX * chromaScaleX,
                             footprintY * chromaScaleY, filter);
    const double yuv[3] = {luma / 255.0, cb / 255.0, cr / 255.0};
    std::array<double, 3> rgb{};
    for (int row = 0; row < 3; ++row) {
        const auto& line = matrix.rows[static_cast<std::size_t>(row)];
        const double value =
            line[0] * yuv[0] + line[1] * yuv[1] + line[2] * yuv[2] + line[3];
        rgb[static_cast<std::size_t>(row)] = std::clamp(value, 0.0, 1.0) * 255.0;
    }
    return rgb;
}

double lumaOf(const std::array<double, 3>& rgb)
{
    return 0.299 * rgb[0] + 0.587 * rgb[1] + 0.114 * rgb[2];
}

double psnr(double squaredError, double samples)
{
    if (samples <= 0.0) {
        return 0.0;
    }
    const double mse = squaredError / samples;
    if (mse <= 0.0) {
        return 99.0;
    }
    return 10.0 * std::log10(255.0 * 255.0 / mse);
}

QRect comparedArea(const QRectF& content, const QSize& size)
{
    const int left = std::max(kMargin, static_cast<int>(std::ceil(content.left())) + kMargin);
    const int top = std::max(kMargin, static_cast<int>(std::ceil(content.top())) + kMargin);
    const int right =
        std::min(size.width() - kMargin, static_cast<int>(std::floor(content.right())) - kMargin);
    const int bottom =
        std::min(size.height() - kMargin, static_cast<int>(std::floor(content.bottom())) - kMargin);
    if (right <= left || bottom <= top) {
        return {};
    }
    return {left, top, right - left, bottom - top};
}

media::ColorMatrix matrixOf(const Nv12Picture& picture)
{
    AVFrame setup{};
    setup.height = picture.height;
    setup.colorspace = AVCOL_SPC_SMPTE170M;
    setup.color_range = AVCOL_RANGE_MPEG;
    return media::yuvToRgb(setup);
}

int outputEdge(const QRectF& content, double fraction)
{
    return static_cast<int>(std::lround(content.x() + fraction * content.width()));
}

int outputEdgeY(const QRectF& content, double fraction)
{
    return static_cast<int>(std::lround(content.y() + fraction * content.height()));
}

}

QRectF flatFieldSource()
{
    return {100.0 / 1080.0, 1900.0 / 2400.0, 880.0 / 1080.0, 400.0 / 2400.0};
}

Nv12Picture makeTestPicture(int width, int height)
{
    QImage canvas(width, height, QImage::Format_RGB32);
    canvas.fill(QColor(255, 255, 255));
    const int barHeight = height / 20;
    const int gridBottom = height * 3 / 10;
    const int checkerBottom = height / 2;
    const int textBottom = height * 3 / 4;
    {
        QPainter painter(&canvas);
        painter.setRenderHint(QPainter::Antialiasing, false);
        const QColor bars[] = {QColor(255, 255, 255), QColor(255, 255, 0),   QColor(0, 255, 255),
                               QColor(0, 255, 0),     QColor(255, 0, 255),   QColor(255, 0, 0),
                               QColor(0, 0, 255),     QColor(0, 0, 0),       QColor(32, 32, 32),
                               QColor(96, 96, 96),    QColor(160, 160, 160), QColor(224, 224, 224)};
        const int barCount = static_cast<int>(std::size(bars));
        const int barWidth = width / barCount;
        for (int i = 0; i < barCount; ++i) {
            painter.fillRect(i * barWidth, 0, barWidth, barHeight, bars[i]);
        }
        painter.setPen(QPen(Qt::black, 1));
        for (int y = barHeight + height / 120; y < gridBottom; y += 8) {
            painter.drawLine(0, y, width - 1, y);
        }
        for (int x = 0; x < width; x += 8) {
            painter.drawLine(x, barHeight + height / 120, x, gridBottom - 1);
        }
        painter.fillRect(0, checkerBottom, width, textBottom - checkerBottom,
                         QColor(235, 235, 235));
        QFont font(QStringLiteral("Segoe UI"));
        int baseline = checkerBottom + height / 24;
        for (const int pixelSize : {9, 10, 12, 14, 18}) {
            font.setPixelSize(pixelSize);
            painter.setFont(font);
            painter.setPen(Qt::black);
            painter.drawText(width / 27, baseline,
                             QStringLiteral("GameScrcpy scaling 0123456789 abcdefg"));
            baseline += height / 27;
        }
        for (int line = 0; line < 40; ++line) {
            painter.drawLine(width / 27, baseline + line * 4, width - width / 27,
                             baseline + line * 4);
        }
        painter.fillRect(QRectF(0.0, static_cast<qreal>(textBottom), static_cast<qreal>(width),
                                static_cast<qreal>(height - textBottom)),
                         QColor(128, 128, 128));
    }

    for (int y = gridBottom; y < checkerBottom; ++y) {
        auto* line = reinterpret_cast<QRgb*>(canvas.scanLine(y));
        for (int x = 0; x < width / 2; ++x) {
            line[x] = ((x + y) & 1) != 0 ? qRgb(0, 0, 0) : qRgb(255, 255, 255);
        }
        const double centerX = static_cast<double>(width) * 0.75;
        const double centerY = static_cast<double>(gridBottom + checkerBottom) * 0.5;
        for (int x = width / 2; x < width; ++x) {
            const double dx = static_cast<double>(x) + 0.5 - centerX;
            const double dy = static_cast<double>(y) + 0.5 - centerY;
            const double value = 0.5 + 0.5 * std::cos(kZonePlate * (dx * dx + dy * dy));
            const int level = static_cast<int>(std::lround(value * 255.0));
            line[x] = qRgb(level, level, level);
        }
    }

    Nv12Picture picture;
    picture.width = width;
    picture.height = height;
    const int chromaWidth = (width + 1) / 2;
    const int chromaHeight = (height + 1) / 2;
    picture.luma.resize(static_cast<std::size_t>(width) * static_cast<std::size_t>(height));
    picture.chroma.resize(static_cast<std::size_t>(chromaWidth) *
                          static_cast<std::size_t>(chromaHeight) * 2U);
    for (int y = 0; y < height; ++y) {
        const auto* line = reinterpret_cast<const QRgb*>(canvas.constScanLine(y));
        for (int x = 0; x < width; ++x) {
            const double r = qRed(line[x]);
            const double g = qGreen(line[x]);
            const double b = qBlue(line[x]);
            const std::size_t at = static_cast<std::size_t>(y) * static_cast<std::size_t>(width) +
                                   static_cast<std::size_t>(x);
            picture.luma[at] = toByte(16.0 + (219.0 / 255.0) * (0.299 * r + 0.587 * g + 0.114 * b));
        }
    }
    for (int y = 0; y < chromaHeight; ++y) {
        for (int x = 0; x < chromaWidth; ++x) {
            double r = 0.0;
            double g = 0.0;
            double b = 0.0;
            int count = 0;
            for (int dy = 0; dy < 2; ++dy) {
                const int row = std::min(height - 1, y * 2 + dy);
                const auto* line = reinterpret_cast<const QRgb*>(canvas.constScanLine(row));
                for (int dx = 0; dx < 2; ++dx) {
                    const QRgb pixel = line[std::min(width - 1, x * 2 + dx)];
                    r += qRed(pixel);
                    g += qGreen(pixel);
                    b += qBlue(pixel);
                    ++count;
                }
            }
            const double scale = 1.0 / static_cast<double>(count);
            r *= scale;
            g *= scale;
            b *= scale;
            const std::size_t at =
                (static_cast<std::size_t>(y) * static_cast<std::size_t>(chromaWidth) +
                 static_cast<std::size_t>(x)) *
                2U;
            picture.chroma[at] =
                toByte(128.0 + (224.0 / 255.0) * (-0.168736 * r - 0.331264 * g + 0.5 * b));
            picture.chroma[at + 1U] =
                toByte(128.0 + (224.0 / 255.0) * (0.5 * r - 0.418688 * g - 0.081312 * b));
        }
    }
    return picture;
}

Comparison compare(const QImage& grab, const Nv12Picture& picture, const QRectF& content,
                   const QRectF& crop, Filter filter)
{
    Comparison result;
    if (grab.isNull() || picture.width <= 0 || picture.height <= 0 || content.width() <= 0.0 ||
        content.height() <= 0.0 || crop.width() <= 0.0 || crop.height() <= 0.0) {
        return result;
    }
    const QImage rgb = grab.convertToFormat(QImage::Format_RGB32);
    const QRect area = comparedArea(content, rgb.size());
    if (area.isEmpty()) {
        return result;
    }
    const int chromaWidth = (picture.width + 1) / 2;
    const int chromaHeight = (picture.height + 1) / 2;
    const Plane planes[3] = {{picture.width, picture.height, 1, picture.luma.data()},
                             {chromaWidth, chromaHeight, 2, picture.chroma.data()},
                             {chromaWidth, chromaHeight, 2, picture.chroma.data() + 1}};
    const media::ColorMatrix matrix = matrixOf(picture);
    const double footprintX = crop.width() * static_cast<double>(picture.width) / content.width();
    const double footprintY = crop.height() * static_cast<double>(picture.height) / content.height();
    double errorRgb = 0.0;
    double errorLuma = 0.0;
    double errorOldRgb = 0.0;
    double errorOldLuma = 0.0;
    double samples = 0.0;
    for (int y = area.top(); y < area.top() + area.height(); ++y) {
        const auto* line = reinterpret_cast<const QRgb*>(rgb.constScanLine(y));
        for (int x = area.left(); x < area.left() + area.width(); ++x) {
            const double localX = (static_cast<double>(x) + 0.5 - content.x()) / content.width();
            const double localY = (static_cast<double>(y) + 0.5 - content.y()) / content.height();
            const double u = crop.x() + localX * crop.width();
            const double v = crop.y() + localY * crop.height();
            const std::array<double, 3> reference =
                colorAt(picture, planes, u, v, footprintX, footprintY, filter, matrix);
            const std::array<double, 3> old =
                colorAt(picture, planes, u, v, footprintX, footprintY, Filter::Bilinear, matrix);
            const std::array<double, 3> actual = {static_cast<double>(qRed(line[x])),
                                                  static_cast<double>(qGreen(line[x])),
                                                  static_cast<double>(qBlue(line[x]))};
            for (std::size_t channel = 0; channel < 3; ++channel) {
                const double error = actual[channel] - reference[channel];
                errorRgb += error * error;
                const double oldError = old[channel] - reference[channel];
                errorOldRgb += oldError * oldError;
            }
            const double actualLuma = lumaOf(actual);
            const double referenceLuma = lumaOf(reference);
            const double oldLuma = lumaOf(old);
            errorLuma += (actualLuma - referenceLuma) * (actualLuma - referenceLuma);
            errorOldLuma += (oldLuma - referenceLuma) * (oldLuma - referenceLuma);
            samples += 1.0;
        }
    }
    result.comparedPixels = static_cast<int>(samples);
    result.rgbPsnr = psnr(errorRgb, samples * 3.0);
    result.lumaPsnr = psnr(errorLuma, samples);
    result.bilinearRgbPsnr = psnr(errorOldRgb, samples * 3.0);
    result.bilinearLumaPsnr = psnr(errorOldLuma, samples);

    const QRectF flat = flatFieldSource();
    const double left = std::max(0.0, (flat.left() - crop.x()) / crop.width());
    const double top = std::max(0.0, (flat.top() - crop.y()) / crop.height());
    const double right = std::min(1.0, (flat.right() - crop.x()) / crop.width());
    const double bottom = std::min(1.0, (flat.bottom() - crop.y()) / crop.height());
    if (right > left && bottom > top) {
        const int firstX = std::max(area.left(), outputEdge(content, left) + 1);
        const int firstY = std::max(area.top(), outputEdgeY(content, top) + 1);
        const int lastX = std::min(area.left() + area.width(), outputEdge(content, right) - 1);
        const int lastY = std::min(area.top() + area.height(), outputEdgeY(content, bottom) - 1);
        if (lastX - firstX >= 8 && lastY - firstY >= 8) {
            double sum = 0.0;
            double sumOfSquares = 0.0;
            double count = 0.0;
            for (int y = firstY; y < lastY; ++y) {
                const auto* line = reinterpret_cast<const QRgb*>(rgb.constScanLine(y));
                for (int x = firstX; x < lastX; ++x) {
                    const double value = static_cast<double>(qGray(line[x]));
                    sum += value;
                    sumOfSquares += value * value;
                    count += 1.0;
                }
            }
            const double mean = sum / count;
            result.flatStd = std::sqrt(std::max(0.0, sumOfSquares / count - mean * mean));
            result.flatMeasured = true;
        }
    }
    return result;
}

QImage simulate(const Nv12Picture& picture, const QRectF& content, const QRectF& crop, QSize size, Filter filter)
{
    QImage image(size, QImage::Format_RGB32);
    image.fill(Qt::black);
    if (picture.width <= 0 || picture.height <= 0 || content.width() <= 0.0 || content.height() <= 0.0) {
        return image;
    }
    const int chromaWidth = (picture.width + 1) / 2;
    const int chromaHeight = (picture.height + 1) / 2;
    const Plane planes[3] = {{picture.width, picture.height, 1, picture.luma.data()},
                             {chromaWidth, chromaHeight, 2, picture.chroma.data()},
                             {chromaWidth, chromaHeight, 2, picture.chroma.data() + 1}};
    const media::ColorMatrix matrix = matrixOf(picture);
    const double footprintX = crop.width() * static_cast<double>(picture.width) / content.width();
    const double footprintY = crop.height() * static_cast<double>(picture.height) / content.height();
    const QRect area = content.toAlignedRect().intersected(image.rect());
    for (int y = area.top(); y <= area.bottom(); ++y) {
        auto* line = reinterpret_cast<QRgb*>(image.scanLine(y));
        for (int x = area.left(); x <= area.right(); ++x) {
            const double u = crop.x() + (static_cast<double>(x) + 0.5 - content.x()) / content.width() * crop.width();
            const double v = crop.y() + (static_cast<double>(y) + 0.5 - content.y()) / content.height() * crop.height();
            const std::array<double, 3> color = colorAt(picture, planes, u, v, footprintX, footprintY, filter, matrix);
            line[x] = qRgb(static_cast<int>(std::lround(std::clamp(color[0], 0.0, 255.0))),
                           static_cast<int>(std::lround(std::clamp(color[1], 0.0, 255.0))),
                           static_cast<int>(std::lround(std::clamp(color[2], 0.0, 255.0))));
        }
    }
    return image;
}

}
