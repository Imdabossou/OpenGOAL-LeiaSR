#pragma once

/*!
 * @file stereo_menu.h
 * The menu for stereoscopic 3D, and a short guided setup.
 */

namespace stereo {

// the contents of the menu
void draw_menu();
// The setup window, if it's open. Call once per frame while the menu bar is visible.
void draw_setup();
// Call when the menu bar is hidden
void hide_setup();

}  // namespace stereo
