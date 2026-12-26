#pragma once

namespace clepsy::start_menu {

// Makes sure the Start menu has a Clepsy shortcut that carries its AppUserModelID.
//
// That is the only place Windows looks up the name and icon of an unpackaged app for its
// media flyout: without one, Clepsy's timers show there as "Unknown app", whatever the
// registry says (that covers notifications only). The installer makes the shortcut; a
// portable copy or a build has to do it itself. One that works, for this copy or another,
// is left alone.
void EnsureShortcut();

} // namespace clepsy::start_menu
