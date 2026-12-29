#ifndef APP_CLASS_LIST_HPP
#define APP_CLASS_LIST_HPP

// C++ cannot look up a class from a string, so a project lists every C++
// class the sim may use with string name so that the code can find it
//
//   AppClassList available_apps = {
//       make_app_class_factory<ClassA>("ClassA"),
//       make_app_class_factory<ClassA>("ClassB"),
//   };
//
//   SimManager sim(path_to_sim_config, available_apps);
//
// Lua scripts (LuaScriptApp) do not have to be listed in AppClassList because 
// Lua scripts are automatically created and used by the framework when they 
// are added to the app_manifest.yaml file

#include <array>
#include <cstddef>
#include <initializer_list>
#include <string>

#include "../config_parsing/app_manifest.hpp"
#include "../sim_main_loop/sim_structs.hpp"
#include "../sim_config.hpp"

struct AppClassFactory {
    std::string class_name;
    SimAppPrototype (*build_prototype)(const AppManifestEntry& entry) = nullptr;
};

// Free functions so a project's list reads make_app_class_factory<GyroSimApp>("GyroSimApp").
// As class members they would have to be static and written with the class name
template<typename AppType>
SimAppPrototype build_app_prototype(const AppManifestEntry& entry);

template<typename AppType>
AppClassFactory make_app_class_factory(const std::string& class_name);

class AppClassList {
public:
    AppClassList(std::initializer_list<AppClassFactory> listed_classes);

    bool is_listed(const std::string& class_name) const;
    const AppClassFactory* get_app_class_factory(const std::string& class_name) const;
    std::string list_class_names() const;

private:
    std::array<AppClassFactory, SimConfig::max_app_number> factories;
    std::size_t count = 0;
};

#include "app_class_list.tpp"

#endif
