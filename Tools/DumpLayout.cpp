// =============================================================================
//  OSHTRO — DumpLayout
//  Prints the front-panel layout (LayoutSpec) as JSON, optionally with the
//  knob positions of a factory preset:   oshtro_layout ["Blade Brass"]
// =============================================================================
#include "GUI/LayoutSpec.h"
#include "Presets/PresetManager.h"

#include <iostream>
#include <string>

int main (int argc, char** argv)
{
    if (argc > 1)
    {
        for (const auto& p : oshtro::PresetManager::factoryPresets())
            if (p.name == argv[1])
            {
                std::cout << oshtro::layout::toJson (p.values.data()) << std::endl;
                return 0;
            }
        std::cerr << "unknown factory preset: " << argv[1] << std::endl;
        return 1;
    }
    std::cout << oshtro::layout::toJson() << std::endl;
    return 0;
}
