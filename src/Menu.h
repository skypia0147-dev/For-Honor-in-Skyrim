#pragma once

// The settings page in SKSE Menu Framework (Nexus 120352), when that mod is installed. Optional: the plugin
// calls the functions its DLL exports by name, so nothing of it is needed to build or to run.
namespace FHIS::Menu {
    void Register();  // kDataLoaded, after Settings::Load
}
