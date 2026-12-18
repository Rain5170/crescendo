#include "dsp/Calibration.h"
#include "core/Log.h"
#include <QFile>
#include <QFileInfo>
#include <QRegExp>
#include <QStringList>
#include <QTextStream>
#include <QVector>
#include <algorithm>
#include <math.h>

namespace cr {

struct ParsedCalibBand {
    int order;
    PeqBandSpec spec;
};

static bool cmpCalibAbsGainDesc(const ParsedCalibBand &a, const ParsedCalibBand &b) {
    double ga = fabs(a.spec.gainDb);
    double gb = fabs(b.spec.gainDb);
    if (ga != gb) return ga > gb;
    return a.order < b.order;
}

static bool cmpCalibOrderAsc(const ParsedCalibBand &a, const ParsedCalibBand &b) {
    return a.order < b.order;
}

static bool mapFilterType(const QString &tok, Biquad::Type &outType) {
    QString u = tok.trimmed().toUpper();
    if (u == QLatin1String("PK") || u == QLatin1String("PEQ") || u == QLatin1String("PEAK")) {
        outType = Biquad::Peaking; return true;
    }
    if (u == QLatin1String("LSC") || u == QLatin1String("LS")) {
        outType = Biquad::LowShelf; return true;
    }
    if (u == QLatin1String("HSC") || u == QLatin1String("HS")) {
        outType = Biquad::HighShelf; return true;
    }
    if (u == QLatin1String("LP") || u == QLatin1String("LPF") || u == QLatin1String("LPQ")) {
        outType = Biquad::LowPass; return true;
    }
    if (u == QLatin1String("HP") || u == QLatin1String("HPF") || u == QLatin1String("HPQ")) {
        outType = Biquad::HighPass; return true;
    }
    return false;
}

Calibration::Calibration()
    : loaded_(false), warnings_(0), truncatedFrom_(0) {}

void Calibration::clear() {
    loaded_ = false;
    name_.clear();
    warnings_ = 0;
    truncatedFrom_ = 0;
    peq_.clear();
}

void Calibration::setSampleRate(int hz) {
    peq_.setSampleRate(hz);
}

void Calibration::reset() {
    peq_.reset();
}

bool Calibration::loadFile(const QString &path, QString *errOut) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) {
        if (errOut) *errOut = QLatin1String("Cannot open calibration file: ") + path;
        return false;
    }
    QTextStream ts(&f);
    ts.setCodec("UTF-8");
    QString text = ts.readAll();
    f.close();
    return loadText(text, QFileInfo(path).completeBaseName(), errOut);
}

static double clampWithWarn(double val, double lo, double hi, const char *field, int &warnings) {
    if (val < lo) {
        ++warnings;
        Log::warn(QString::fromLatin1("Calibration: clamped %1 (%2 -> %3)").arg(QLatin1String(field)).arg(val).arg(lo));
        return lo;
    }
    if (val > hi) {
        ++warnings;
        Log::warn(QString::fromLatin1("Calibration: clamped %1 (%2 -> %3)").arg(QLatin1String(field)).arg(val).arg(hi));
        return hi;
    }
    return val;
}

bool Calibration::loadText(const QString &text, const QString &fallbackName, QString *errOut) {
    clear();
    if (text.trimmed().isEmpty()) {
        if (errOut) *errOut = QLatin1String("Empty calibration text");
        return false;
    }

    QString parsedName = fallbackName;
    double preamp = 0.0;
    int warnings = 0;
    QVector<ParsedCalibBand> bands;

    QStringList lines = text.split(QRegExp(QLatin1String("[\r\n]+")), QString::SkipEmptyParts);
    for (int i = 0; i < lines.size(); ++i) {
        QString line = lines[i].trimmed();
        if (line.isEmpty() || line.startsWith(QLatin1Char('#')) || line.startsWith(QLatin1Char(';'))) {
            continue;
        }
        QString low = line.toLower();

        if (low.startsWith(QLatin1String("name:"))) {
            parsedName = line.mid(5).trimmed();
            continue;
        }
        if (low.startsWith(QLatin1String("sample_rate:"))) {
            continue;
        }
        if (low.startsWith(QLatin1String("preamp:"))) {
            QString rest = line.mid(7).trimmed();
            rest.remove(QLatin1String("dB"), Qt::CaseInsensitive);
            bool ok = false;
            double v = rest.trimmed().toDouble(&ok);
            if (!ok) {
                if (errOut) *errOut = QString::fromLatin1("Invalid preamp at line %1").arg(i + 1);
                return false;
            }
            preamp = clampWithWarn(v, -20.0, 12.0, "preamp", warnings);
            continue;
        }

        // Format 1: Crescendo .ceq "filter: TYPE FC GAIN Q"
        if (low.startsWith(QLatin1String("filter:"))) {
            QString rest = line.mid(7).trimmed();
            QStringList toks = rest.split(QRegExp(QLatin1String("\\s+")), QString::SkipEmptyParts);
            if (toks.size() < 4) {
                if (errOut) *errOut = QString::fromLatin1("Missing fields in filter line %1").arg(i + 1);
                return false;
            }
            Biquad::Type ftype = Biquad::Peaking;
            if (!mapFilterType(toks[0], ftype)) {
                if (errOut) *errOut = QString::fromLatin1("Unsupported filter type '%1'").arg(toks[0]);
                return false;
            }
            bool okF = false, okG = false, okQ = false;
            double fc = toks[1].toDouble(&okF);
            double g = toks[2].toDouble(&okG);
            double q = toks[3].toDouble(&okQ);
            if (!okF || !okG || !okQ) {
                if (errOut) *errOut = QString::fromLatin1("Invalid numeric field at line %1").arg(i + 1);
                return false;
            }
            ParsedCalibBand b;
            b.order = bands.size();
            b.spec.type = ftype;
            b.spec.freqHz = clampWithWarn(fc, 20.0, 20000.0, "Fc", warnings);
            b.spec.gainDb = clampWithWarn(g, -20.0, 12.0, "Gain", warnings);
            b.spec.q = clampWithWarn(q, 0.1, 30.0, "Q", warnings);
            b.spec.enabled = true;
            bands.append(b);
            continue;
        }

        // Format 2: EqualizerAPO / AutoEq "Filter N: ON|OFF TYPE Fc <f> Hz Gain <g> dB Q <q>"
        if (low.startsWith(QLatin1String("filter "))) {
            int colon = line.indexOf(QLatin1Char(':'));
            if (colon < 0) {
                if (errOut) *errOut = QString::fromLatin1("Malformed Filter line %1").arg(i + 1);
                return false;
            }
            QString rest = line.mid(colon + 1).trimmed();
            QStringList toks = rest.split(QRegExp(QLatin1String("\\s+")), QString::SkipEmptyParts);
            if (toks.size() < 2) {
                if (errOut) *errOut = QString::fromLatin1("Incomplete Filter line %1").arg(i + 1);
                return false;
            }
            QString stateTok = toks[0].toUpper();
            if (stateTok == QLatin1String("OFF")) {
                continue;
            }
            int typePos = (stateTok == QLatin1String("ON")) ? 1 : 0;
            if (typePos >= toks.size()) {
                if (errOut) *errOut = QString::fromLatin1("Missing filter type at line %1").arg(i + 1);
                return false;
            }
            Biquad::Type ftype = Biquad::Peaking;
            if (!mapFilterType(toks[typePos], ftype)) {
                if (errOut) *errOut = QString::fromLatin1("Unsupported filter type '%1'").arg(toks[typePos]);
                return false;
            }
            bool hasFc = false, hasGain = false, hasQ = false;
            double fc = 0.0, gain = 0.0, q = 0.0;
            for (int t = typePos + 1; t < toks.size(); ++t) {
                QString key = toks[t].toUpper();
                if (key == QLatin1String("FC") && t + 1 < toks.size()) {
                    fc = toks[t + 1].toDouble(&hasFc);
                    ++t;
                } else if (key == QLatin1String("GAIN") && t + 1 < toks.size()) {
                    gain = toks[t + 1].toDouble(&hasGain);
                    ++t;
                } else if (key == QLatin1String("Q") && t + 1 < toks.size()) {
                    q = toks[t + 1].toDouble(&hasQ);
                    ++t;
                }
            }
            if (!hasFc || !hasQ || ((ftype == Biquad::Peaking || ftype == Biquad::LowShelf || ftype == Biquad::HighShelf) && !hasGain)) {
                if (errOut) *errOut = QString::fromLatin1("Missing Fc/Gain/Q field at line %1").arg(i + 1);
                return false;
            }
            ParsedCalibBand b;
            b.order = bands.size();
            b.spec.type = ftype;
            b.spec.freqHz = clampWithWarn(fc, 20.0, 20000.0, "Fc", warnings);
            b.spec.gainDb = clampWithWarn(gain, -20.0, 12.0, "Gain", warnings);
            b.spec.q = clampWithWarn(q, 0.1, 30.0, "Q", warnings);
            b.spec.enabled = true;
            bands.append(b);
            continue;
        }
    }

    if (bands.isEmpty()) {
        if (errOut) *errOut = QLatin1String("No valid filter bands found in calibration file");
        return false;
    }

    if (bands.size() > ParametricEq::MaxBands) {
        truncatedFrom_ = bands.size();
        ++warnings;
        Log::warn(QString::fromLatin1("Calibration: %1 filters exceed max 10; keeping top 10 by |gain|").arg(bands.size()));
        std::sort(bands.begin(), bands.end(), cmpCalibAbsGainDesc);
        bands.resize(ParametricEq::MaxBands);
        std::sort(bands.begin(), bands.end(), cmpCalibOrderAsc);
    }

    peq_.clear();
    peq_.setPreampDb(preamp);
    peq_.setBandCount(bands.size());
    for (int i = 0; i < bands.size(); ++i) {
        peq_.setBand(i, bands[i].spec);
    }
    name_ = parsedName.isEmpty() ? QLatin1String("Calibration") : parsedName;
    warnings_ = warnings;
    loaded_ = true;
    return true;
}

void Calibration::magnitudeSq(double c1, double s1, double c2, double s2, double &num2, double &den2) const {
    if (!loaded_) {
        num2 = 1.0;
        den2 = 1.0;
        return;
    }
    peq_.magnitudeSq(c1, s1, c2, s2, num2, den2);
}

double Calibration::magnitudeDb(double freqHz) const {
    if (!loaded_) return 0.0;
    return peq_.magnitudeDb(freqHz);
}

void Calibration::process(qint32 *interleaved24, int frames) {
    if (!loaded_ || frames <= 0 || !interleaved24) return;
    peq_.process(interleaved24, frames);
}

} // namespace cr
