#pragma once

#include "StateJson.h"

// Saved state: one JSON file in %LOCALAPPDATA%\Clepsy\state.json.
namespace clepsy::storage {

// Returns nothing when there is no saved state yet (first run) or it can't be read.
std::optional<StateDto> Load();
// Writes atomically (temp file, then replace).
void Save(StateDto const& state);

} // namespace clepsy::storage
