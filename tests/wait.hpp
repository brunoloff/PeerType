#pragma once

#include <QCoreApplication>
#include <QDeadlineTimer>
#include <QThread>

namespace peertype::testing {

// Runs the event loop until condition holds or the timeout passes; returns whether it held.
template <typename Condition> bool waitUntil(Condition condition, int timeoutMs = 10000) {
    QDeadlineTimer deadline(timeoutMs);
    while (!condition()) {
        if (deadline.hasExpired())
            return false;
        QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
        QThread::msleep(2);
    }
    return true;
}

} // namespace peertype::testing
