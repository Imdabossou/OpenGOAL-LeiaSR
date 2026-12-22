#pragma once

/*!
 * @file leiasr_legacy.h
 * Support for LeiaSR installs made before LeiaSR had a runtime library (1.34 and similar), such as
 * the ones supplied with the display. Windows only. The LeiaSR SDK doesn't find those.
 */

#include <cstdint>
#include <memory>
#include <string>

namespace stereo {

class LegacyLeiaSr {
 public:
  struct State {
    bool has_lens = false;
    bool lens_wanted = false;
    bool lens_on = false;
    bool display_found = false;
    int64_t left = 0, top = 0, right = 0, bottom = 0;
    std::string error;  // empty if there was none
  };

  // window is a HWND, and the GL context must be current. If this fails, it returns nullptr and
  // sets error.
  static std::unique_ptr<LegacyLeiaSr> create(void* window, std::string& error);
  ~LegacyLeiaSr();
  LegacyLeiaSr(const LegacyLeiaSr&) = delete;
  LegacyLeiaSr& operator=(const LegacyLeiaSr&) = delete;

  // Draw a side-by-side texture to the current framebuffer and viewport.
  bool weave(unsigned texture, int width, int height, unsigned format, std::string& error);
  State state();
  // The positions of the eyes, relative to the middle of the display. Call after weave.
  bool eyes(float left[3], float right[3]);
  bool enable_lens(std::string& error);
  std::string version();

 private:
  LegacyLeiaSr() = default;

  [[maybe_unused]] void* m_context = nullptr;
  [[maybe_unused]] void* m_weaver = nullptr;
  [[maybe_unused]] void* m_lens = nullptr;
  std::string m_lens_error;
  [[maybe_unused]] unsigned m_texture = 0;
  [[maybe_unused]] int m_width = 0;
  [[maybe_unused]] int m_height = 0;
};

}  // namespace stereo
