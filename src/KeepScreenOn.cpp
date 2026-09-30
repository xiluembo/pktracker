#include "KeepScreenOn.h"

#include <QtCore/QMutex>

#ifdef Q_OS_ANDROID
#  include <QCoreApplication>
#  include <QJniObject>
#  include <QNativeInterface>
#endif

#ifdef Q_OS_WIN
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  include <windows.h>
#endif

namespace KeepScreenOn {
namespace {

QMutex& mutex()
{
    static QMutex m;
    return m;
}

bool& enabledState()
{
    static bool enabled = false;
    return enabled;
}

#ifdef Q_OS_ANDROID
void applyAndroid(bool enabled)
{
    // FLAG_KEEP_SCREEN_ON = 0x00000080
    constexpr jint kFlagKeepScreenOn = 0x00000080;
    QJniObject activity = QNativeInterface::QAndroidApplication::context();
    if (!activity.isValid()) {
        return;
    }
    QJniObject window = activity.callObjectMethod("getWindow", "()Landroid/view/Window;");
    if (!window.isValid()) {
        return;
    }
    if (enabled) {
        window.callMethod<void>("addFlags", "(I)V", kFlagKeepScreenOn);
    } else {
        window.callMethod<void>("clearFlags", "(I)V", kFlagKeepScreenOn);
    }
}
#endif

#ifdef Q_OS_WIN
void applyWindows(bool enabled)
{
    if (enabled) {
        ::SetThreadExecutionState(ES_CONTINUOUS | ES_DISPLAY_REQUIRED | ES_SYSTEM_REQUIRED);
    } else {
        ::SetThreadExecutionState(ES_CONTINUOUS);
    }
}
#endif

} // namespace

void setEnabled(bool enabled)
{
    QMutexLocker lock(&mutex());
    if (enabledState() == enabled) {
        return;
    }
    enabledState() = enabled;

#ifdef Q_OS_ANDROID
    // addFlags/clearFlags precisam rodar na UI thread do Android.
    QNativeInterface::QAndroidApplication::runOnAndroidMainThread([enabled]() {
        applyAndroid(enabled);
    });
#elif defined(Q_OS_WIN)
    applyWindows(enabled);
#else
    Q_UNUSED(enabled);
#endif
}

} // namespace KeepScreenOn
