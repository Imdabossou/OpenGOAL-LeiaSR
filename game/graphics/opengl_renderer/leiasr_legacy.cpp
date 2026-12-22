#include "leiasr_legacy.h"

#ifdef _WIN32

#include <climits>
#include <exception>
#include <type_traits>
#include <typeindex>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace stereo {
namespace {

// The parts of LeiaSR's C++ interface which are needed. The order of the functions and base classes
// must be the same as in sr/utility/commoninterfaces.h, sr/weaver/IWeaverBase.h,
// sr/weaver/glweaver.h and sr/world/display/display.h of the LeiaSR SDK.
// test/stereo/legacy_abi checks this.
class IDestroyable {
 public:
  virtual void destroy() = 0;
};

class IQueryInterface {
 protected:
  virtual void* queryInterface(std::type_index type) = 0;
};

class IWeaverBase1 : virtual IQueryInterface {
 public:
  virtual void setWindowHandle(HWND handle) = 0;
  virtual void weave() = 0;
  virtual void enableLateLatching(bool enable) = 0;
  virtual bool isLateLatchingEnabled() const = 0;
  virtual void setShaderSRGBConversion(bool read, bool write) = 0;
  virtual void setLatencyInFrames(uint64_t latency) = 0;
  virtual void setLatency(uint64_t latency) = 0;
  virtual uint64_t getLatency() const = 0;
  virtual void getPredictedEyePositions(float left[3], float right[3]) = 0;

 protected:
  virtual ~IWeaverBase1() = default;
};

class IGLWeaver1 : public virtual IDestroyable,
                   public virtual IQueryInterface,
                   public virtual IWeaverBase1 {
 public:
  virtual void setInputViewTexture(unsigned texture, int width, int height, unsigned format) = 0;

 protected:
  virtual ~IGLWeaver1() = 0;
};

union Recti {
  int64_t p[4];
  struct {
    int64_t left, top, right, bottom;
  } r;
};

class IDisplay : public virtual IQueryInterface {
 public:
  virtual bool isValid() const = 0;
  virtual uint64_t identifier() const = 0;
  virtual int getResolutionHeight() const = 0;
  virtual int getResolutionWidth() const = 0;
  virtual int getPhysicalResolutionHeight() const = 0;
  virtual int getPhysicalResolutionWidth() const = 0;
  virtual float getPhysicalSizeHeight() const = 0;
  virtual float getPhysicalSizeWidth() const = 0;
  virtual float getDotPitch() const = 0;
  virtual Recti getLocation() = 0;

 protected:
  virtual ~IDisplay() = default;
};

class IDisplayManager : public virtual IQueryInterface {
 public:
  virtual IDisplay* getPrimaryActiveSRDisplay() = 0;

 protected:
  virtual ~IDisplayManager() = default;
};

struct Functions {
  // SimulatedRealityCore.dll
  void* (*new_context)(bool lens_preference);
  void (*initialize_context)(void* context);
  void (*delete_context)(void* context);
  // SimulatedRealityDisplays.dll
  void* (*create_lens)(void* context);
  bool (*is_lens_enabled)(void* lens);
  bool (*is_lens_wanted)(void* lens);
  void (*enable_lens)(void* lens);
  IDisplayManager* (*get_display_manager)(void* context);  // may be missing
  // SimulatedRealityOpenGL.dll. A reference is passed in the same way as a pointer.
  int (*create_weaver)(void* context, HWND window, IGLWeaver1** weaver);
  // SimulatedReality.dll
  const char* (*get_version)();  // may be missing
};

// where LeiaSR says it is installed, with a \ at the end, or empty
std::wstring find_folder() {
  wchar_t text[MAX_PATH] = {};
  DWORD size = sizeof(text);
  if (RegGetValueW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Dimenco\\Simulated Reality", nullptr,
                   RRF_RT_REG_SZ | RRF_RT_REG_EXPAND_SZ | RRF_SUBKEY_WOW6464KEY, nullptr, text,
                   &size) == ERROR_SUCCESS &&
      text[0]) {
    std::wstring folder = text;
    if (folder.back() != L'\\') {
      folder += L'\\';
    }
    return folder + L"bin\\";
  }
  const DWORD length = GetEnvironmentVariableW(L"ProgramFiles", text, MAX_PATH);
  if (length > 0 && length < MAX_PATH) {
    return std::wstring(text) + L"\\LeiaSR\\Platform\\bin\\";
  }
  return {};
}

std::string to_utf8(const std::wstring& text) {
  std::string result(text.size() * 3, '\0');
  result.resize(WideCharToMultiByte(CP_UTF8, 0, text.data(), (int)text.size(), result.data(),
                                    (int)result.size(), nullptr, nullptr));
  return result;
}

HMODULE load_library(const std::wstring& folder, const wchar_t* name, DWORD& code) {
  HMODULE library = nullptr;
  if (!folder.empty()) {
    // the flag makes it find the other libraries it needs in the same folder.
    library = LoadLibraryExW((folder + name).c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
    code = GetLastError();
  }
  if (!library) {
    library = LoadLibraryW(name);
    if (!library && folder.empty()) {
      code = GetLastError();
    }
  }
  return library;
}

// The libraries stay loaded until the game exits.
const Functions* load_functions(std::string& error) {
  static Functions functions;
  static bool loaded = false;
  if (loaded) {
    return &functions;
  }

  const std::wstring folder = find_folder();
  auto load = [&](const wchar_t* name) {
    DWORD code = 0;
    HMODULE library = load_library(folder, name, code);
    if (!library && error.empty()) {
      error = "could not load " + to_utf8(folder + name) + " (error " + std::to_string(code) + ")";
    }
    return library;
  };
  auto find = [&](HMODULE library, const char* name, auto& out) {
    out = library ? (std::remove_reference_t<decltype(out)>)(void*)GetProcAddress(library, name)
                  : nullptr;
    if (!out && error.empty()) {
      error = std::string("the installed LeiaSR doesn't have ") + name;
    }
  };

  Functions f = {};
  error.clear();
  const auto core = load(L"SimulatedRealityCore.dll");
  find(core, "newSRContextLensPreference", f.new_context);
  find(core, "initializeSRContext", f.initialize_context);
  find(core, "deleteSRContext", f.delete_context);
  const auto displays = load(L"SimulatedRealityDisplays.dll");
  find(displays, "createSwitchableLensHint", f.create_lens);
  find(displays, "isLensEnabled", f.is_lens_enabled);
  find(displays, "isLensEnabledByPreference", f.is_lens_wanted);
  find(displays, "lensEnableHint", f.enable_lens);
  const auto opengl = load(L"SimulatedRealityOpenGL.dll");
  // WeaverErrorCode SR::CreateGLWeaver(SR::SRContext&, HWND, SR::IGLWeaver1**)
  find(opengl,
       "?CreateGLWeaver@SR@@YA?AW4WeaverErrorCode@@AEAVSRContext@1@PEAUHWND__@@"
       "PEAPEAVIGLWeaver1@1@@Z",
       f.create_weaver);
  if (!error.empty()) {
    return nullptr;
  }

  std::string ignored = "-";
  std::swap(error, ignored);
  find(displays, "GetDisplayManagerInstance", f.get_display_manager);
  find(load(L"SimulatedReality.dll"), "getSRPlatformVersion", f.get_version);
  std::swap(error, ignored);

  functions = f;
  loaded = true;
  return &functions;
}

// LeiaSR reports most problems by throwing. Returns false and sets error if it did.
template <typename F>
bool guarded(std::string& error, F&& f) {
  try {
    f();
    return true;
  } catch (const std::exception& e) {
    error = e.what();
  } catch (...) {
    error = "unknown error";
  }
  if (error.empty()) {
    error = "unknown error";
  }
  return false;
}

const Functions& functions() {
  std::string ignored;
  return *load_functions(ignored);  // an object only exists if they were loaded
}

}  // namespace

std::unique_ptr<LegacyLeiaSr> LegacyLeiaSr::create(void* window, std::string& error) {
  const auto* f = load_functions(error);
  if (!f) {
    return nullptr;
  }
  std::unique_ptr<LegacyLeiaSr> result(new LegacyLeiaSr);
  std::string reason;

  if (!guarded(reason, [&] { result->m_context = f->new_context(true); }) || !result->m_context) {
    error = "could not connect to the LeiaSR service: " + (reason.empty() ? "no context" : reason);
    return nullptr;
  }
  // Without a lens, the display may still work. The caller finds this out with state().
  guarded(result->m_lens_error, [&] { result->m_lens = f->create_lens(result->m_context); });

  int code = 0;
  IGLWeaver1* weaver = nullptr;
  reason.clear();
  const bool ok =
      guarded(reason, [&] { code = f->create_weaver(result->m_context, (HWND)window, &weaver); });
  if (!ok || code != 0 || !weaver) {
    error = "could not create the weaver: " +
            (reason.empty() ? "error " + std::to_string(code) : reason);
    return nullptr;
  }
  result->m_weaver = weaver;

  // must be done after everything that uses the context was created
  if (!guarded(reason, [&] { f->initialize_context(result->m_context); })) {
    error = "could not start eye tracking: " + reason;
    return nullptr;
  }
  return result;
}

LegacyLeiaSr::~LegacyLeiaSr() {
  std::string ignored;
  if (m_weaver) {
    guarded(ignored, [&] { ((IGLWeaver1*)m_weaver)->destroy(); });
  }
  if (m_context) {
    // this also deletes the lens
    guarded(ignored, [&] { functions().delete_context(m_context); });
  }
}

bool LegacyLeiaSr::weave(unsigned texture,
                         int width,
                         int height,
                         unsigned format,
                         std::string& error) {
  return guarded(error, [&] {
    auto* weaver = (IGLWeaver1*)m_weaver;
    if (texture != m_texture || width != m_width || height != m_height) {
      weaver->setInputViewTexture(texture, width, height, format);
      m_texture = texture;
      m_width = width;
      m_height = height;
    }
    weaver->weave();
  });
}

bool LegacyLeiaSr::eyes(float left[3], float right[3]) {
  std::string ignored;
  return guarded(ignored, [&] { ((IGLWeaver1*)m_weaver)->getPredictedEyePositions(left, right); });
}

LegacyLeiaSr::State LegacyLeiaSr::state() {
  State result;
  const auto& f = functions();
  if (m_lens) {
    result.has_lens = true;
    guarded(result.error, [&] {
      result.lens_on = f.is_lens_enabled(m_lens);
      result.lens_wanted = f.is_lens_wanted(m_lens);
    });
  } else {
    result.error = m_lens_error;
  }
  if (f.get_display_manager) {
    guarded(result.error, [&] {
      auto* manager = f.get_display_manager(m_context);
      auto* display = manager ? manager->getPrimaryActiveSRDisplay() : nullptr;
      if (display && display->isValid()) {
        const auto area = display->getLocation().r;
        result.display_found = true;
        result.left = area.left;
        result.top = area.top;
        result.right = area.right;
        result.bottom = area.bottom;
      }
    });
  } else {
    // This version can't tell where the display is, so assume that the game is on it.
    result.display_found = true;
    result.left = result.top = INT_MIN;
    result.right = result.bottom = INT_MAX;
  }
  return result;
}

bool LegacyLeiaSr::enable_lens(std::string& error) {
  return m_lens && guarded(error, [&] { functions().enable_lens(m_lens); });
}

std::string LegacyLeiaSr::version() {
  std::string result, ignored;
  if (functions().get_version) {
    guarded(ignored, [&] {
      const char* text = functions().get_version();
      result = text ? text : "";
    });
  }
  return result.empty() ? "unknown version" : result;
}

}  // namespace stereo

#else

namespace stereo {

std::unique_ptr<LegacyLeiaSr> LegacyLeiaSr::create(void*, std::string& error) {
  error = "only supported on Windows";
  return nullptr;
}
LegacyLeiaSr::~LegacyLeiaSr() {}
bool LegacyLeiaSr::weave(unsigned, int, int, unsigned, std::string&) {
  return false;
}
bool LegacyLeiaSr::eyes(float*, float*) {
  return false;
}
LegacyLeiaSr::State LegacyLeiaSr::state() {
  return {};
}
bool LegacyLeiaSr::enable_lens(std::string&) {
  return false;
}
std::string LegacyLeiaSr::version() {
  return {};
}

}  // namespace stereo

#endif
