#include "runtime/appstate.h"

#include "platform/platform.h"

namespace tibia::runtime {

namespace {
App g_app;
}

App& app()
{
    return g_app;
}

std::string App::getOs() const
{
    return tibia::platform::osName();
}

}
