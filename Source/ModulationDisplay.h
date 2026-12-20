#pragma once

// Lets the editor show how far each modulation destination is currently being moved,
// without the GUI code depending on the processor class.
struct ModulationDisplay
{
    virtual ~ModulationDisplay() = default;

    // Current modulation offset for a Params::ModDest, in normalised (0..1) parameter units.
    virtual float getModulationOffset (int dest) const noexcept = 0;
};
