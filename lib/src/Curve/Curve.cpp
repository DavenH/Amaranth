#include <fstream>
#include "Curve.h"

#include <Array/VecOps.h>

#include "../Util/NumberUtils.h"

using std::fstream;
float*** Curve::table = nullptr;

ostream& operator<<(ostream& stream, TransformParameters t) {
    stream.precision(3);
    stream << "theta:\t" << t.theta * 180 / M_PI << "\n" << "scaleX:\t" << t.scaleX << "\n"
            << "scaleY:\t" << t.scaleY << "\n" << "shear:\t" << t.shear << "\n" << "sinrot:\t"
            << t.sinrot << "\n" << "cosrot:\t" << t.cosrot << "\n" << "dpole:\t" << t.dpole << "\n"
            << "ypole:\t" << t.ypole << "\n" << "d:\t" << t.d.x << " " << t.d.y << "\n" << "\n";
    return stream;
}

Curve::Curve(const Intercept& one, Intercept two, Intercept thr) :
        a(one)
    ,   b(two)
    ,   c(thr) {
    nullify();
    validate();
    update();
}

Curve::Curve(Vertex2& one, Vertex2& two, Vertex2& thr) {
    a = Intercept(one.x, one.y);
    b = Intercept(two.x, two.y);
    c = Intercept(thr.x, thr.y);

    nullify();
    validate();
    update();
}

Curve::Curve(const Curve& curve) :
        a               (curve.a)
    ,   b               (curve.b)
    ,   c               (curve.c)
    ,   tp              (curve.tp)
    ,   resIndex        (curve.resIndex)
    ,   curveRes        (curve.curveRes)
    ,   waveIdx         (curve.waveIdx)
    ,   tableCurveIdx   (curve.tableCurveIdx)
    ,   tableCurvePos   (curve.tableCurvePos)
    ,   interpolate     (curve.interpolate) {
    VecOps::copy(curve.transformX, transformX, resolution);
    VecOps::copy(curve.transformY, transformY, resolution);
}

void Curve::validate() {
  #ifdef _DEBUG
    jassert(a.x <= b.x);
    jassert(b.x <= c.x);
    jassert(a.x < c.x);

    if (a.x >= c.x) {
        a.x -= 0.0002f;
        b.x -= 0.0001f;
    } else {
        if (b.x > c.x) {
            b.x = c.x - 0.0001f;
        }

        if(a.x > b.x) {
            a.x = b.x - 0.0001f;
        }
    }
  #endif
}

// must be done independently of constructor / destructor
// as these will be called during vector copy
void Curve::construct() {
  #if USE_IPP_AFFINE_TRANSFORM
    affineMatrix = ippsMalloc_32f(16);
    transformX = ippsMalloc_32f(resolution);
    transformY = ippsMalloc_32f(resolution);
    paired = ippsMalloc_32f(resolution * 2);
    dest = ippsMalloc_32f(2 * (resolution << resIndex));
  #endif
}

void Curve::destruct() {

}


void Curve::calcTable() {
    if (table != nullptr) {
        return;
    }

    table = new float** [resolutions];
    for (int r = 0; r < resolutions; ++r) {
        table[r] = new float* [numCurvelets];
        for (int j = 0; j < numCurvelets; ++j) {
            table[r][j] = VecOps::allocate<Float32>(2 * resolution >> r);
        }
    }

    float tn, temp, x, y, value, sx;
    int res;
    const float pi = MathConstants<float>::pi;

    for (int r = 0; r < resolutions; ++r) {
        for (int i = 0; i < numCurvelets; ++i) {
            x = double(i) / numCurvelets;
            sx = pi / 2 * (2 * x - x * x);
            tn = ::tan(sx);
            res = resolution >> r;

            for (int j = 0; j < res / 2; ++j) {
                y = yValue(i, j, res);
                temp = tn - y * tn + 2.0 / pi;
                float acosArg = jlimit(-1.f, 1.f, y / temp);
                value = 0.5f * ::acosf(acosArg) * temp / (1 + tn * pi / 2) + 0.5f;

                table[r][i][res - 1 - j] = value;
                table[r][i][res - 1 - j + res] = y;
            }

            for (int j = res / 2; j < res; ++j) {
                table[r][i][res - 1 - j] = 1 - table[r][i][j];
                table[r][i][res - 1 - j + res] = table[r][i][j + res];
            }
        }
    }
}

double Curve::function(const double x, const double t) {
    double tant = tanf(t);
    double tantz = tant + 1 - x;
    const float pi = MathConstants<float>::pi;
    return 2.0 / pi * acos(tant * x / tantz) * tantz / (tant + 1);
}

float Curve::yValue(int theta, int index, int res) {
    const float pi = MathConstants<float>::pi;
    double tan, root, x, xx, ret;
    xx      = double(theta) / numCurvelets;
    tan     = ::tan(pi / 2 * (2 * xx - xx * xx));
    root    = (2.0 / pi + tan) / (1 + tan);
    x       = 2 * double(index) / (res - 0.9999);
    ret     = (1 - (x - 1) * (x - 1)) * root;
    return ret;
}

void Curve::deleteTable() {
    if (table) {
        for (int r = 0; r < resolutions; r++) {
            for (int j = 0; j < numCurvelets; ++j) {
                VecOps::deallocate(table[r][j]);
            }

            delete[] table[r];
        }

        delete[] table;
        table = nullptr;
    }
}

void Curve::update() {
    updateCurrentIndex();
}

void Curve::setResIndex(int index) {
    resIndex = index;
}

namespace {
    struct CurveletTransform {
        float xx;
        float xy;
        float yx;
        float yy;

        CurveletTransform scaled(float weight) const {
            return { xx * weight, xy * weight, yx * weight, yy * weight };
        }

        void accumulate(float u, float v, float& x, float& y) const {
            x += u * xx;
            y += u * yx;
            x += v * xy;
            y += v * yy;
        }
    };
}

void Curve::recalculateCurve() {
    // the curve uses a time-guide, so no need for transform array
    if (b.padAfter || b.padBefore) {
        recalculatedPadded();
        tp.scaleY = 1.f;
        return;
    }

    float m, dx, dyca, distbi, distbd;
    float diff;

    Vertex2 icpt;

    dx   = (c.x - a.x);
    dyca = (c.y - a.y);

    Complex32 cvec = { dx, dyca };
    // ippsPhase_32fc(&cvec, &tp.theta, 1);
    tp.theta = std::atan2(dyca, dx);

    float ntheta = -tp.theta;
    tp.sinrot = std::sin(ntheta);
    tp.cosrot = std::cos(ntheta);

    // ippsSin_32f_A21(&ntheta, &tp.sinrot, 1);
    // ippsCos_32f_A24(&ntheta, &tp.cosrot, 1);

    float dist2 = dx * dx + dyca * dyca;
    dist2 = std::sqrt(dist2);

    // good luck understanding this
    tp.scaleX   = dist2;
    m           = dyca / dx;
    icpt.x      = (m * m * a.x + b.y * m - a.y * m + b.x) / (1.f + m * m);      // not cheap, can improve?
    icpt.y      = m * (icpt.x - a.x) + a.y;
    tp.d.x      = 0.5f * (a.x + c.x);
    tp.d.y      = 0.5f * (a.y + c.y);
    tp.ypole    = a.y + m * (b.x - a.x) < b.y ? 1 : -1;
    tp.dpole    = tp.d.x < icpt.x ? 1 : -1;
    distbi      = (b.x - icpt.x) * (b.x - icpt.x) + (b.y - icpt.y) * (b.y - icpt.y);
    distbd      = (b.x - tp.d.x) * (b.x - tp.d.x) + (b.y - tp.d.y) * (b.y - tp.d.y);
    diff        = distbd - distbi;

    if (diff < 0) {
        diff = 0;
    }

    diff = std::sqrt(diff);
    tp.shear = diff * tp.dpole * tp.ypole;

    distbi = std::sqrt(distbi);
    tp.scaleY = distbi;

    const CurveletTransform transform {
        tp.scaleX * tp.cosrot,
        tp.ypole * (tp.cosrot * tp.shear + tp.sinrot * tp.scaleY),
        tp.scaleX * tp.sinrot * -1,
        tp.ypole * (-tp.sinrot * tp.shear + tp.cosrot * tp.scaleY)
    };
    const int res = resolution >> resIndex;
    const float alpha = interpolate ? 1.f - (tableCurvePos - tableCurveIdx) : 1.f;
    const float* current = table[resIndex][tableCurveIdx];
    const float* next = tableCurveIdx < numCurvelets - 1 && alpha < 1.f
            ? table[resIndex][tableCurveIdx + 1] : nullptr;

    // Keep the origin loop-invariant so both coordinates vectorize in one pass.
    const float originX = a.x;
    const float originY = a.y;
    const auto currentTransform = transform.scaled(alpha);
    const auto nextTransform = transform.scaled(1.f - alpha);
    for (int i = 0; i < res; ++i) {
        float x = originX;
        float y = originY;
        currentTransform.accumulate(current[i], current[i + res], x, y);
        if (next != nullptr) {
            nextTransform.accumulate(next[i], next[i + res], x, y);
        }
        transformX[i] = x;
        transformY[i] = y;
    }
}

void Curve::recalculatedPadded() {
    int res = resolution >> resIndex;
    Buffer tx(transformX, res);
    Buffer ty(transformY, res);
    tx.set(b.x);
    ty.set(b.y);
}

float Curve::getCentreX() {
    return 0.33333f * (a.x + b.x + c.x);
}

bool Curve::operator==(const Curve& other) const {
    return a == other.a && b == other.b && c == other.c;
}

void Curve::updateCurrentIndex() {
    NumberUtils::constrain<float>(b.shp, 0.f, 1.f);
    tableCurvePos = (numCurvelets - 1) * b.shp;
    tableCurveIdx = int(tableCurvePos);
}
