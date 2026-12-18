#ifndef CRESCENDO_PLATFORM_CALLMONITOR_H
#define CRESCENDO_PLATFORM_CALLMONITOR_H

#include <QObject>

namespace cr {

class CallMonitorSymbianImpl;

class CallMonitor : public QObject {
    Q_OBJECT
public:
    explicit CallMonitor(QObject *parent = 0);
    ~CallMonitor();

    void start();
    void stop();

signals:
    void callStarted();
    void callEnded();

private:
    friend class CallMonitorSymbianImpl;
    void onSymbianCallState(bool active);
    CallMonitorSymbianImpl *impl_;
    bool inCall_;
};

} // namespace cr

#endif // CRESCENDO_PLATFORM_CALLMONITOR_H
