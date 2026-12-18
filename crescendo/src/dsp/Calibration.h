#ifndef CRESCENDO_DSP_CALIBRATION_H
#define CRESCENDO_DSP_CALIBRATION_H

#include <QString>
#include "dsp/ParametricEq.h"

namespace cr {

class Calibration {
public:
    Calibration();

    void clear();
    void setSampleRate(int hz);
    void reset();

    bool loadFile(const QString &path, QString *errOut = 0);
    bool loadText(const QString &text, const QString &fallbackName = QString(), QString *errOut = 0);

    bool isLoaded() const { return loaded_; }
    bool isNeutral() const { return !loaded_ || peq_.isNeutral(); }
    QString name() const { return name_; }
    double preampDb() const { return peq_.preampDb(); }
    int bandCount() const { return loaded_ ? peq_.bandCount() : 0; }
    int truncatedFrom() const { return truncatedFrom_; }
    int warningsCount() const { return warnings_; }

    double magnitudeDb(double freqHz) const;
    void magnitudeSq(double c1, double s1, double c2, double s2, double &num2, double &den2) const;
    double preampDbPublic() const { return loaded_ ? peq_.preampDb() : 0.0; }
    void process(qint32 *interleaved24, int frames);

private:
    bool loaded_;
    QString name_;
    int warnings_;
    int truncatedFrom_;
    ParametricEq peq_;
};

} // namespace cr

#endif // CRESCENDO_DSP_CALIBRATION_H
