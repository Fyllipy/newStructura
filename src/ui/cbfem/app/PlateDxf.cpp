#include "PlateDxf.h"

#include <QJsonArray>

#include <algorithm>
#include <vector>

namespace Structura::Cbfem {

namespace {

struct Rect {
    double u0, v0, u1, v1;
};

QString number(double v) { return QString::number(v, 'g', 12); }

void pair(QString &out, int code, const QString &value) { out += QString::number(code) + QLatin1Char('\n') + value + QLatin1Char('\n'); }

void line(QString &out, const QString &layer, double x0, double y0, double x1, double y1)
{
    pair(out, 0, QStringLiteral("LINE"));
    pair(out, 8, layer);
    pair(out, 10, number(x0));
    pair(out, 20, number(y0));
    pair(out, 11, number(x1));
    pair(out, 21, number(y1));
}

/// Coordenadas distintas, crescentes, dos lados da chapa e dos recortes (limitadas a chapa).
std::vector<double> cuts(double length, const std::vector<Rect> &removed, bool alongU)
{
    std::vector<double> x {0.0, length};
    for (const Rect &r : removed) {
        for (const double v : {alongU ? r.u0 : r.v0, alongU ? r.u1 : r.v1}) {
            x.push_back(std::clamp(v, 0.0, length));
        }
    }
    std::sort(x.begin(), x.end());
    x.erase(std::unique(x.begin(), x.end(), [](double a, double b) { return b - a < 1e-6; }), x.end());
    return x;
}

/// Contorno do material (chapa menos recortes): lados entre celula cheia e celula vazia, emendados quando colineares.
void outline(QString &out, const QString &layer, double offset, double width, double height, const std::vector<Rect> &removed)
{
    const std::vector<double> x = cuts(width, removed, true), y = cuts(height, removed, false);
    const int nx = static_cast<int>(x.size()) - 1, ny = static_cast<int>(y.size()) - 1;
    const auto solid = [&](int i, int j) {
        if (i < 0 || j < 0 || i >= nx || j >= ny) {
            return false;
        }
        const double u = 0.5 * (x[i] + x[i + 1]), v = 0.5 * (y[j] + y[j + 1]);
        return std::none_of(removed.begin(), removed.end(), [&](const Rect &r) { return u > r.u0 && u < r.u1 && v > r.v0 && v < r.v1; });
    };
    for (int j = 0; j <= ny; ++j) {   // lados horizontais
        for (int i = 0; i < nx; ++i) {
            if (solid(i, j) == solid(i, j - 1)) {
                continue;
            }
            const bool above = solid(i, j);
            int last = i;
            while (last + 1 < nx && solid(last + 1, j) != solid(last + 1, j - 1) && solid(last + 1, j) == above) {
                ++last;
            }
            line(out, layer, offset + x[i], y[j], offset + x[last + 1], y[j]);
            i = last;
        }
    }
    for (int i = 0; i <= nx; ++i) {   // lados verticais
        for (int j = 0; j < ny; ++j) {
            if (solid(i, j) == solid(i - 1, j)) {
                continue;
            }
            const bool right = solid(i, j);
            int last = j;
            while (last + 1 < ny && solid(i, last + 1) != solid(i - 1, last + 1) && solid(i, last + 1) == right) {
                ++last;
            }
            line(out, layer, offset + x[i], y[j], offset + x[i], y[last + 1]);
            j = last;
        }
    }
}

/// Celulas da grade dos vertices que ficam fora do contorno ortogonal (mesma regra do calculo).
void removeOutside(const QJsonArray &shape, std::vector<Rect> &removed)
{
    std::vector<std::pair<double, double>> o;
    std::vector<double> x, y;
    for (const QJsonValue &v : shape) {
        o.emplace_back(v.toArray().at(0).toDouble(), v.toArray().at(1).toDouble());
        x.push_back(o.back().first);
        y.push_back(o.back().second);
    }
    for (auto *l : {&x, &y}) {
        std::sort(l->begin(), l->end());
        l->erase(std::unique(l->begin(), l->end()), l->end());
    }
    for (std::size_t j = 0; j + 1 < y.size(); ++j) {
        for (std::size_t i = 0; i + 1 < x.size(); ++i) {
            const double u = 0.5 * (x[i] + x[i + 1]), v = 0.5 * (y[j] + y[j + 1]);
            bool inside = false;
            for (std::size_t k = 0; k < o.size(); ++k) {
                const auto &a = o[k], &b = o[(k + 1) % o.size()];
                if (a.first == b.first && a.first > u && (a.second > v) != (b.second > v)) {
                    inside = !inside;
                }
            }
            if (!inside) {
                removed.push_back({x[i], y[j], x[i + 1], y[j + 1]});
            }
        }
    }
}

QString layerName(const QString &id)
{
    QString out;
    for (const QChar c : id.toUpper()) {
        out += (c.unicode() < 128 && (c.isLetterOrNumber() || c == QLatin1Char('-') || c == QLatin1Char('_'))) ? c : QLatin1Char('_');
    }
    return out.isEmpty() ? QStringLiteral("CHAPA") : out.left(31);
}

} // namespace

QString buildPlateDxf(const QJsonObject &model, QStringList *skipped)
{
    QString entities;
    double offset = 0.0;
    for (const QJsonValue &value : model.value(QLatin1String("plates")).toArray()) {
        const QJsonObject p = value.toObject();
        const QString id = p.value(QLatin1String("id")).toString();
        const double width = p.value(QLatin1String("width")).toDouble(), height = p.value(QLatin1String("height")).toDouble();
        if (!(width > 0.0) || !(height > 0.0)) {
            if (skipped) {
                skipped->append(id);
            }
            continue;
        }
        const QString layer = layerName(id);
        std::vector<Rect> removed;
        for (const QJsonValue &c : p.value(QLatin1String("cutouts")).toArray()) {
            const QJsonObject r = c.toObject();
            removed.push_back({r.value(QLatin1String("u0")).toDouble(), r.value(QLatin1String("v0")).toDouble(), r.value(QLatin1String("u1")).toDouble(), r.value(QLatin1String("v1")).toDouble()});
        }
        removeOutside(p.value(QLatin1String("outline")).toArray(), removed);
        outline(entities, layer, offset, width, height, removed);
        for (const QJsonValue &h : p.value(QLatin1String("holes")).toArray()) {
            const QJsonObject hole = h.toObject();
            pair(entities, 0, QStringLiteral("CIRCLE"));
            pair(entities, 8, layer);
            pair(entities, 10, number(offset + hole.value(QLatin1String("u")).toDouble()));
            pair(entities, 20, number(hole.value(QLatin1String("v")).toDouble()));
            pair(entities, 40, number(0.5 * hole.value(QLatin1String("diameter")).toDouble()));
        }
        pair(entities, 0, QStringLiteral("TEXT"));
        pair(entities, 8, layer);
        pair(entities, 10, number(offset));
        pair(entities, 20, number(-15.0));
        pair(entities, 40, QStringLiteral("8"));
        pair(entities, 1, id + QStringLiteral("  t=") + number(p.value(QLatin1String("thickness")).toDouble()));
        offset += width + 50.0;
    }
    if (entities.isEmpty()) {
        return {};
    }
    QString out;
    pair(out, 0, QStringLiteral("SECTION"));
    pair(out, 2, QStringLiteral("ENTITIES"));
    out += entities;
    pair(out, 0, QStringLiteral("ENDSEC"));
    pair(out, 0, QStringLiteral("EOF"));
    return out;
}

} // namespace Structura::Cbfem
