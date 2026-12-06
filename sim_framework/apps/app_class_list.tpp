#ifndef APP_CLASS_LIST_TPP
#define APP_CLASS_LIST_TPP

#include "app_class_list.hpp"

#include <type_traits>
#include <utility>

#include "sim_app_base.hpp"

// Called by SimManager once per enabled manifest entry of this class
template<typename AppType>
SimAppPrototype build_app_prototype(const AppManifestEntry& entry) {
    AppType generic_sim_app(entry.instance_name, entry.execution_rate_hz, entry.priority, entry.config_file);

    SimAppPrototype app_prototype(std::move(generic_sim_app));

    app_prototype.tlm.level             = entry.tlm_level;
    app_prototype.tlm.rate_hz           = entry.tlm_rate_hz;
    app_prototype.tlm.class_name        = entry.class_name;
    app_prototype.tlm.execution_rate_hz = entry.execution_rate_hz;

    return app_prototype;
}

template<typename AppType>
AppClassFactory make_app_class_factory(const std::string& class_name) {
    static_assert(std::is_base_of_v<SimAppBase, AppType>, "AppType must derive from SimAppBase");

    AppClassFactory factory;

    factory.class_name      = class_name;
    factory.build_prototype = build_app_prototype<AppType>;

    return factory;
}

#endif
