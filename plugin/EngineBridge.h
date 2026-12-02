// DtBlkFix plugin: the engine as seen from the JUCE wrapper.
//
// The engine's headers bring in windows.h, VSTGUI and "using namespace std", which don't mix
// with JUCE, so the wrapper only sees this interface (EngineBridge.cpp is the engine side).

#pragma once

#include <stddef.h>
#include <stdint.h>
#include <string>
#include <vector>

namespace dtblkfix {

// tempo & song position for a buffer
struct SongPos {
  bool tempo_valid = false, ppq_valid = false, playing = false;
  double tempo = 120.0, ppq = 0.0;
  int sig_num = 4, sig_den = 4;
};

// what the engine tells the wrapper
class EngineListener {
public:
  virtual ~EngineListener() {}
  virtual void paramChangedByEditor(int index, float value) = 0;
  virtual void beginEdit(int index) = 0;
  virtual void endEdit(int index) = 0;
  virtual void latencyChanged() = 0;
  // Size or Skin picked in the editor, or its rows changed (called from inside the
  // editor's event handling)
  virtual void viewChangeRequested(int scale_pct, int skin_idx) = 0;
  // a program was picked in the editor and is now loaded (called from inside the editor's event
  // handling): tell the host, and reopen the editor (its rows may have changed)
  virtual void programChangedByEditor() = 0;
  // a link was clicked in the editor
  virtual void openUrl(const char* /*url*/) {}
};

class Engine {
public:
  // load FFTW, presets & images from the "dtblkfx" folder next to the plugin (once), false if the
  // engine can't run
  static bool init();

  // skins: "Original" (the dtblkfx folder itself) and each folder in dtblkfx\skins
  static std::vector<std::string> skinNames();

  // UI sizes offered in the Size menu, in percent, and the range the window can be dragged to
  static std::vector<int> scales();
  static int minScale() { return 100; }
  static int maxScale() { return 300; }

  explicit Engine(EngineListener* listener);
  ~Engine();

  // parameters, 0..1
  int numParams() const;
  float getParam(int index);
  void setParam(int index, float value);
  std::string paramName(int index);
  std::string paramDisplay(int index);

  // programs (factory presets, editable)
  int numPrograms() const;
  int getProgram();
  void setProgram(int index);
  std::string programName(int index);
  void setProgramName(int index, const std::string& name);

  // the original chunk format (all programs, or one program for isPreset)
  std::vector<uint8_t> getChunk(bool is_preset);
  bool setChunk(const void* data, size_t size, bool is_preset);

  // audio
  void prepare(double sample_rate, int max_block);
  void suspend();
  void resume();
  void process(const float* const* in, float* const* out, int n, const SongPos* pos);
  int latency() const;

  // editor: size in pixels at a scale, open in a window made by createEditorWindow(); size_pct is
  // the size shown in the editor & reported back, when it's drawn at another scale (0: scale_pct)
  bool hasEditor() const;
  void editorSize(int scale_pct, int& width, int& height) const;
  void* createEditorWindow(int width, int height);
  bool openEditor(void* window, int scale_pct, int skin_idx, int size_pct = 0);
  void closeEditor();
  void idleEditor();

  // leave out a corner_w x corner_h rectangle at the bottom right of the editor window (width x
  // height pixels), where the wrapper's resize grip goes; 0 for none
  static void setEditorWindowCorner(void* window, int width, int height, int corner_w, int corner_h);

  // the open editor's background & label colours (0xrrggbb), for the resize grip
  bool editorColours(uint32_t& background, uint32_t& label) const;

private:
  struct Impl;
  Impl* impl;
  Engine(const Engine&) = delete;
  Engine& operator=(const Engine&) = delete;
};

} // namespace dtblkfix
