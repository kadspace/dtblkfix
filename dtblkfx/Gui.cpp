/**************************************************************************************************
Copyright (c) 2005-2006 Darrell Tam
email: darrell.barrell@gmail.com

Top-level DtBlkFx gui

Holds the following panels:
    1x GlobalCtrl
    2x spectrogram
    4x FxCtrl


History
        Date       Version    Programmer         Comments
        16/2/03    1.0        Darrell Tam		Created


This program is free software; you can redistribute it and/or modify it under the terms of the GNU
General Public License as published by the Free Software Foundation; either version 2 of the
License, or (at your option) any later version.

This program is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without
even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
General Public License for more details.

***************************************************************************************************/
#include <StdAfx.h>

#define GUI_GLOBAL_EXTERN

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <valarray>

#include <algorithm>
#include <shlobj.h>
#include <string>

#include "BlkFxParam.h"
#include "DTBlkFx.hpp"

#include "Gui.h"
#include "Spectrogram.h"

#define LOG_FILE_NAME "c:\\temp\\temp\\gui.html"
#include "Debug.h"

using namespace std;
using namespace VSTGUI;

enum { SGRAM_MENU_ID = 1000, SIZE_MENU_ID = 1010, SKIN_MENU_ID = 1020 };

//-------------------------------------------------------------------------------------------------
Array<const char*, 7> g_sgram_menu_strings = {"Input L+R",
                                              "Input Left",
                                              "Input Right",
                                              "Output L+R",
                                              "Output Left",
                                              "Output Right",
                                              "Paused"};

//-------------------------------------------------------------------------------------------------
// channel map matches menu string
static bool g_stereo_ch_menu_map[/*in-out*/ 2][/*menu*/ 7][/*ch*/ 2] = {
    {
        // in
        {true, true},   // L+R in
        {true, false},  // left in only
        {false, true},  // right in only
        {false, false}, // L+R out
        {false, false}, // left out only
        {false, false}, // right out only
        {false, false}  // paused
    },
    {
        // out
        {false, false}, // L+R in
        {false, false}, // left in only
        {false, false}, // right in only
        {true, true},   // L+R out
        {true, false},  // left out only
        {false, true},  // right out only
        {false, false}  // paused
    }};

#if 0
//-------------------------------------------------------------------------------------------------
void GenerateAmpOverlay(CContextRGBA* bm)
// generate exponential amplitude gfx into _amp_bm
// this code was written (instead of just using a normal bitmap) back when the whole gui was
// going to be scalable
{
	if(!bm->ok()) return;

	int width = bm->getWidth();
	int height = bm->getHeight();
	float fwidth = (float)width;
	float fheight = (float)height;

	// generate an exponential curve
	int zero_db = (int)(0.6f*fwidth);
	float xscale = 1.0f/zero_db;
	float yscale = 0.8f*fheight;
	CPoint p;
	for(int x = 0; x < width; x++) {
		float top = yscale*(1-powf(20.0f, (float)p.x*xscale)/20.0f);

		int i_top = (int)floorf(top);

		Ptr2dRGBA p = bm->get2d(x, /*y*/0);
		for(int y = 0; y < height; y++) {
			// totally transparent
			if(y < i_top)
				p.setTransparent();

			// completely covered
			else if(y != i_top)
				p.set(/*r*/255, /*g*/0, /*b*/0);

			// partially covered
			else p.set(/*r*/255, /*g*/0, /*b*/0, RndToInt(255.0f*(1.0f-top+(float)i_top)));

			p.incY();
		}
	}
}
#endif

//-------------------------------------------------------------------------------------------------
Gui::Gui(AudioEffect* effect)
    : AEffGUIEditor(effect)
{
  LOGG("", "Gui::Gui" << VAR(this));
  _ok = false;

  // DtBlkFix: original images & size until setView() is called
  _images.splash_bg = Images::g_splash_bg;
  _images.glob_bg = Images::g_glob_bg;
  _images.fx_bg = Images::g_fx_bg;
  for (int i = 0; i < 2; i++) {
    _images.slider_bg[i] = DtPopupHSlider::Images::g_bg[i];
    _images.slider_knob[i] = DtPopupHSlider::Images::g_knob[i];
  }
  _scale = 1.0f;
  _size_pct = 100;
  _skin_idx = 0;
  _view_listener = NULL;
  _settings_open = false;
  _user_preset = -1;
  _name_edit = NULL;
  _name_edit_result = 0;
  _click_away = NULL;
  _relayout_requested = false;

  /*AEffGUIEditor*/ frame = 0;

  /*AEffGUIEditor::rect*/
  rect.left = 0;
  rect.top = 0;
  layoutRows(); // DtBlkFix: rect.right & rect.bottom

  // build the colour gradient map for the spectrograms, each 5 element array
  // contains: position (0..1), R, G, B, A
  Array<float, 5> col_vec[] = {/*   pos     R     G     B     A*/
                               {0.0f, 0.0f, 0.0f, 0.0f, 1.0f},
                               {0.2f, 0.0f, 0.0f, 1.0f, 1.0f},
                               {0.4f, 0.0f, 1.0f, 1.0f, 1.0f},
                               {0.6f, 0.0f, 0.8f, 0.0f, 1.0f},
                               {0.8f, 1.0f, 1.0f, 0.0f, 1.0f},
                               {1.0f, 1.0f, 0.0f, 0.0f, 1.0f}};
  _col_map.resize(1000);
  GenerateGradientRGBA(_col_map, TO_RNG(col_vec));
}

//-------------------------------------------------------------------------------------------------
void Gui::setView(float scale, const GuiImages& images, const std::vector<std::string>& skin_names,
                  int skin_idx, const std::vector<int>& scales_pct,
                  GuiViewListener* listener, int size_pct)
// DtBlkFix: UI scale & skin, call while closed; size_pct is the size shown & reported,
// when the images are drawn at a different scale (e.g. for a high density display)
{
  _scale = scale;
  _size_pct = size_pct > 0 ? size_pct : RndToInt(scale * 100.0f);
  _images = images;
  _skin_names = skin_names;
  _skin_idx = skin_idx;
  _scales_pct = scales_pct;
  _view_listener = listener;
}

//-------------------------------------------------------------------------------------------------
void Gui::makePalette()
// DtBlkFix: light or dark text & boxes, from the brightness of the global controls' background
{
  ulong32 c = PtrRGBA(_images.glob_bg->data())._get(); // bottom left, plain background
  _palette.dark = ((c >> 16) & 0xff) * 3 + ((c >> 8) & 0xff) * 6 + (c & 0xff) < 1280;
  if (_palette.dark) {
    _palette.label = CColorRGB(150, 146, 190);
    _palette.value = CColorRGB(238, 238, 245);
    _palette.hover = CColorRGB(255, 128, 128);
    _palette.box = CColorRGB(20, 23, 32);
    _palette.box_line = CColorRGB(74, 80, 104);
    _palette.link = CColorRGB(120, 170, 255);
  }
  else {
    _palette.label = CColorRGB(112, 112, 124);
    _palette.value = CColorRGB(22, 22, 28);
    _palette.hover = CColorRGB(200, 40, 60);
    _palette.box = CColorRGB(252, 252, 254);
    _palette.box_line = CColorRGB(186, 188, 202);
    _palette.link = CColorRGB(30, 100, 210);
  }
}

//-------------------------------------------------------------------------------------------------
// DtBlkFix: user presets
//-------------------------------------------------------------------------------------------------
std::string Gui::userPresetDir(bool create)
{
  std::string dir;
  const char* env = getenv("DTBLKFIX_PRESET_DIR");
  if (env && *env)
    dir = env;
  else {
    char docs[MAX_PATH] = {0};
    if (FAILED(SHGetFolderPathA(NULL, CSIDL_PERSONAL, NULL, 0, docs)))
      return "";
    dir = std::string(docs) + "\\DtBlkFix";
    if (create)
      CreateDirectoryA(dir.c_str(), NULL);
    dir += "\\Presets";
  }
  if (create)
    CreateDirectoryA(dir.c_str(), NULL);
  return dir;
}

//-------------------------------------------------------------------------------------------------
static bool ReadPresetFile(const std::string& file, std::string* line)
// the first line of a preset file
{
  FILE* f = fopen(file.c_str(), "rb");
  if (!f)
    return false;
  char buf[4096] = {0};
  bool ok = fgets(buf, sizeof(buf), f) != NULL;
  fclose(f);
  *line = buf;
  while (!line->empty() && (line->back() == '\n' || line->back() == '\r'))
    line->pop_back();
  return ok && line->find(':') != std::string::npos;
}

//-------------------------------------------------------------------------------------------------
void Gui::readUserPresets()
{
  _user_presets.clear();
  std::string dir = userPresetDir(false);
  if (dir.empty())
    return;
  WIN32_FIND_DATAA fd;
  HANDLE h = FindFirstFileA((dir + "\\*.txt").c_str(), &fd);
  if (h == INVALID_HANDLE_VALUE)
    return;
  do {
    if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
      continue;
    UserPreset p;
    p.file = dir + "\\" + fd.cFileName;
    std::string line;
    if (!ReadPresetFile(p.file, &line))
      continue;
    p.name = line.substr(0, line.find(':'));
    if (!p.name.empty())
      _user_presets.push_back(p);
  } while (FindNextFileA(h, &fd));
  FindClose(h);
  std::sort(_user_presets.begin(), _user_presets.end(), [](const UserPreset& a, const UserPreset& b) {
    return _stricmp(a.name.c_str(), b.name.c_str()) < 0;
  });
}

//-------------------------------------------------------------------------------------------------
bool Gui::loadUserPreset(int k)
// into the current program: every parameter (the host is told of each) and the name
{
  if (!idx_within(k, _user_presets))
    return false;
  std::string line;
  if (!ReadPresetFile(_user_presets[k].file, &line))
    return false;
  DtBlkFx::BlkFxProgram prog(line.c_str());
  for (int i = 0; i < BlkFxParam::TOTAL_NUM; i++)
    blkFx()->setParameterAutomated(i, prog.params[i]);
  blkFx()->setProgramName(prog.getName());
  _user_preset = k;
  if (_view_listener)
    _view_listener->guiPresetLoaded();
  if (_header)
    _header->invalid(); // all of it: the number, name and buttons
  return true;
}

//-------------------------------------------------------------------------------------------------
std::string Gui::presetName(const char* typed)
{
  std::string name = typed;
  for (size_t i = 0; i < name.size(); i++)
    if (name[i] == ':' || (unsigned char)name[i] < ' ')
      name[i] = '-';
  while (!name.empty() && name.back() == ' ')
    name.pop_back();
  while (!name.empty() && name[0] == ' ')
    name.erase(0, 1);
  if (name.size() > 31)
    name.resize(31);
  return name;
}

//-------------------------------------------------------------------------------------------------
std::string Gui::userPresetFile(const std::string& name, bool create_dir)
// named after the preset, with characters Windows won't take in a file name replaced
{
  std::string dir = userPresetDir(create_dir);
  if (dir.empty())
    return "";
  std::string file_name = name;
  for (size_t i = 0; i < file_name.size(); i++)
    if (strchr("\\/:*?\"<>|", file_name[i]))
      file_name[i] = '_';
  return dir + "\\" + file_name + ".txt";
}

//-------------------------------------------------------------------------------------------------
bool Gui::saveUserPreset(const char* name_in)
// the current program, as a user preset of this name (replacing one of the same name), which also
// becomes the current program's name
{
  std::string name = presetName(name_in);
  if (name.empty())
    return false;
  std::string file = userPresetFile(name, true);
  if (file.empty())
    return false;

  FILE* f = fopen(file.c_str(), "wb");
  if (!f)
    return false;
  fprintf(f, "%s:", name.c_str());
  for (int i = 0; i < BlkFxParam::TOTAL_NUM; i++)
    fprintf(f, "%s%.9g", i ? " " : "", blkFx()->getCurrParam(i));
  fprintf(f, "\r\n");
  bool ok = fclose(f) == 0;
  if (!ok)
    return false;

  CharArray<32> prog_name;
  prog_name << name.c_str();
  blkFx()->setProgramName(prog_name);
  readUserPresets();
  _user_preset = -1;
  for (int k = 0; k < (int)_user_presets.size(); k++)
    if (_user_presets[k].name == name)
      _user_preset = k;
  if (_view_listener)
    _view_listener->guiPresetLoaded();
  if (_header)
    _header->invalid(); // all of it: the number, name and buttons
  return true;
}

extern void* hInstance;

//-------------------------------------------------------------------------------------------------
static LRESULT CALLBACK NameEditProc(HWND wnd, UINT msg, WPARAM wp, LPARAM lp)
// the name box: Enter saves, Escape (or losing the focus) cancels
{
  Gui* gui = (Gui*)GetWindowLongPtrA(wnd, GWLP_USERDATA);
  WNDPROC base = (WNDPROC)GetPropA(wnd, "DtBlkFixBase");
  if (gui) {
    if (msg == WM_KEYDOWN && wp == VK_RETURN) {
      gui->_name_edit_result = 1;
      return 0;
    }
    if (msg == WM_KEYDOWN && wp == VK_ESCAPE) {
      gui->_name_edit_result = 2;
      return 0;
    }
    if (msg == WM_CHAR && (wp == '\r' || wp == 27 || wp == ':'))
      return 0; // no beep, and no ':'
    if (msg == WM_KILLFOCUS && !gui->_name_edit_result)
      gui->_name_edit_result = 2;
    if (msg == WM_GETDLGCODE)
      return DLGC_WANTALLKEYS;
  }
  return CallWindowProcA(base, wnd, msg, wp, lp);
}

//-------------------------------------------------------------------------------------------------
// DtBlkFix: over the whole editor while a name is typed, but for the save button (which saves):
// a click anywhere else cancels. It's there for as long as the editor is open (the frame may still
// point to it after a click, until the button comes up) and only reacts to the mouse while active.
class ClickAway : public CView {
public:
  ClickAway(Gui* gui, const CRect& size, const CRect& save)
      : CView(size)
      , _gui(gui)
      , _save(save)
  {
    setActive(false);
  }
  void setActive(bool active) { setMouseableArea(active ? size : CRect(0, 0, 0, 0)); }
  virtual bool hitTest(const CPoint& where, const long buttons)
  {
    return !where.isInside(_save) && CView::hitTest(where, buttons);
  }
  virtual CMouseEventResult onMouseDown(CPoint& where, const long& buttons)
  {
    if (!_gui->_name_edit_result)
      _gui->_name_edit_result = 2;
    return kMouseEventHandled;
  }
  virtual void draw(CDrawContext* context) { setDirty(false); }

private:
  Gui* _gui;
  CRect _save;
};

//-------------------------------------------------------------------------------------------------
void Gui::startNameEdit()
{
  if (_name_edit || !frame || !_header)
    return;
  HWND parent = (HWND)frame->getSystemWindow();
  // the editor's drawing mustn't paint over the box
  SetWindowLongA(parent, GWL_STYLE, GetWindowLongA(parent, GWL_STYLE) | WS_CLIPCHILDREN);
  // over the preset's name, in pixels
  CRect r = Offset(TopLeft(_header), CastCRect(_header->_preset_menu));
  int x0 = RndToInt(r.left * _scale), y0 = RndToInt(r.top * _scale);
  int x1 = RndToInt(r.right * _scale), y1 = RndToInt(r.bottom * _scale);
  HWND edit = CreateWindowExA(0, "EDIT", "", WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL,
                              x0, y0, x1 - x0, y1 - y0, parent, NULL, (HINSTANCE)hInstance, NULL);
  if (!edit)
    return;
  HFONT font = CreateFontA(-RndToInt(11.0f * _scale), 0, 0, 0, FW_BOLD, 0, 0, 0, ANSI_CHARSET,
                           OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY,
                           VARIABLE_PITCH | FF_SWISS, "Arial");
  SetPropA(edit, "DtBlkFixFont", font);
  SendMessageA(edit, WM_SETFONT, (WPARAM)font, TRUE);
  SendMessageA(edit, EM_SETLIMITTEXT, 31, 0);
  char name[256] = {0};
  blkFx()->getProgramName(name);
  SetWindowTextA(edit, name);
  SendMessageA(edit, EM_SETSEL, 0, -1);
  SetWindowLongPtrA(edit, GWLP_USERDATA, (LONG_PTR)this);
  SetPropA(edit, "DtBlkFixBase", (HANDLE)GetWindowLongPtrA(edit, GWLP_WNDPROC));
  SetWindowLongPtrA(edit, GWLP_WNDPROC, (LONG_PTR)NameEditProc);
  _name_edit_result = 0;
  _name_edit = edit;
  if (_click_away)
    _click_away->setActive(true);
  SetFocus(edit);
  if (_header)
    _header->invalid(); // all of it: the number, name and buttons
}

//-------------------------------------------------------------------------------------------------
bool Gui::confirmReplace()
// true to go ahead with saving the name typed: it's not a preset yet, or the user says replace it
{
  char typed[256] = {0};
  GetWindowTextA((HWND)_name_edit, typed, sizeof(typed));
  std::string name = presetName(typed);
  std::string file = name.empty() ? "" : userPresetFile(name, false);
  FILE* f = file.empty() ? NULL : fopen(file.c_str(), "rb");
  if (!f)
    return true;
  fclose(f);

  std::string title = "\"" + name + "\" is already a preset";
  HMENU menu = CreatePopupMenu();
  AppendMenuA(menu, MF_STRING | MF_GRAYED, 3, title.c_str());
  AppendMenuA(menu, MF_SEPARATOR, 0, NULL);
  AppendMenuA(menu, MF_STRING, 1, "Replace it");
  AppendMenuA(menu, MF_STRING, 2, "Cancel");
  RECT r;
  GetWindowRect((HWND)_name_edit, &r);
  int pick = (int)TrackPopupMenu(menu, TPM_RETURNCMD | TPM_LEFTALIGN | TPM_TOPALIGN, r.left, r.bottom, 0,
                                 (HWND)frame->getSystemWindow(), NULL);
  DestroyMenu(menu);
  return pick == 1;
}

//-------------------------------------------------------------------------------------------------
void Gui::endNameEdit()
{
  HWND edit = (HWND)_name_edit;
  if (!edit)
    return;
  char name[256] = {0};
  GetWindowTextA(edit, name, sizeof(name));
  int result = _name_edit_result;
  _name_edit = NULL;
  _name_edit_result = 0;
  if (_click_away)
    _click_away->setActive(false);
  SetWindowLongPtrA(edit, GWLP_WNDPROC, (LONG_PTR)GetPropA(edit, "DtBlkFixBase"));
  HFONT font = (HFONT)GetPropA(edit, "DtBlkFixFont");
  RemovePropA(edit, "DtBlkFixBase");
  RemovePropA(edit, "DtBlkFixFont");
  DestroyWindow(edit);
  if (font)
    DeleteObject(font);
  if (result == 1)
    saveUserPreset(name);
  if (_header)
    _header->invalid(); // all of it: the number, name and buttons
}

//-------------------------------------------------------------------------------------------------
void Gui::toggleSettings()
// DtBlkFix: the listener reopens us, with the settings page or the spectrograms
{
  _settings_open = !_settings_open;
  requestRelayout();
}

//-------------------------------------------------------------------------------------------------
void Gui::selectProgram(int program)
// DtBlkFix: the listener loads it and tells the host (and reopens us: the rows may change)
{
  if (_view_listener && program >= 0 && program < blkFx()->getNumPrograms()) {
    _user_preset = -1;
    _view_listener->guiProgramChange(program);
  }
  if (_header)
    _header->invalid(); // all of it: the number, name and buttons
}

//-------------------------------------------------------------------------------------------------
Gui::~Gui()
{
  LOGG("", "Gui::~Gui" << VAR(this));
}

//-------------------------------------------------------------------------------------------------
bool /*success*/ Gui::openSgram(int i, CPoint* p)
{
  LOGG("", "Gui::openSgram" << VAR(this) << VAR(i) << VAR(*p));

  // determine size of sgram based on splash background size
  CRect splash_bg_rect =
      GetTile(_images.splash_bg, /*num x*/ 1, /*num y*/ 2, /*idx x*/ 0, /*idx y*/ i);

  //
  NewView(_sgram[i], frame);

  //
  _sgram[i]->init(MoveTo(*p, splash_bg_rect), // size of window
                  _pix_hz,  // pixel to freq & width of client (Spectrogram does NOT take a copy)
                  _col_map, // colour map
                  BlkFxParam::octaveFrac() // fraction of total span per octave
  );

  //
  p->y += splash_bg_rect.getHeight();

  //
  if (!_sgram[i]->ok()) {
    LOG("background:#f00", "Gui::openSgram failed");
    return false;
  }

  // add a menu in stereo mode
  if (BlkFxParam::AUDIO_CHANNELS == 2) {
    NewView(_sgram_menu[i], _sgram[i]);

    _sgram_menu[i]->setSize(MoveToOrigin(_sgram[i]));
    _sgram_menu[i]->setTag(SGRAM_MENU_ID + i);
    _sgram_menu[i]->setListener(this);
    _sgram_menu[i]->setStyle(kCheckStyle);

    for (int j = 0; j < g_sgram_menu_strings.size(); j++)
      _sgram_menu[i]->addEntry(g_sgram_menu_strings[j], j);

    _sgram_menu[i]->setValue(i ? 3 : 0);
    _sgram[i]->setName(g_sgram_menu_strings[i ? 3 : 0]);
  }
  else {
    _sgram[i]->setName(i ? "Output" : "Input");
  }

  // draw into the sgram bitmap
  CContextRGBA* sgram_dc = _sgram[i]->getImage();

  // copy background image
  _images.splash_bg->blend(
      sgram_dc,                                                  // dest draw context
      TopLeft(_sgram[i]) - TopLeft(_sgram[i]->getDisplayRect()), // destination point
      splash_bg_rect,                                            // src rect
      255,                                                       // overall alpha
      false                                                      // use source alpha?
  );

  // write some text on the second sgram
  if (i != 1)
    return true;

  // draw some stuff into the second sgram
  sgram_dc->setFontColor(CColorRGB(255, 255, 255));
  sgram_dc->setFillColor(CColorRGB(0, 0, 0));
  sgram_dc->setFont(kNormalFont, /*sz*/ 0, kBoldFace);
  CRect txt_r(0, 10, sgram_dc->getWidth(), 10 + 15);

  const char* tip[] = {"~", "Hi there BlkFx user", "~"};
  for (int l = 0; l < 3; l++) {
    OutlineDrawString(sgram_dc, txt_r, tip[l]);
    txt_r.offset(0, 15);
  }

  CharArray<128> str;
  Rng<char> s = str;

#ifdef STEREO
  s = s << "Stereo";
#else
  s = s << "Mono";
#endif

  s = s << " (compiled " __DATE__ ")";
#ifdef _DEBUG
  s = s << " DEBUG";
#endif

  txt_r.offset(0, 5);
  OutlineDrawString(sgram_dc, txt_r, str);
  return true;
}

//-------------------------------------------------------------------------------------------------
bool Gui::open(void* system_window)
// virtual, override AEffGUIEditor::open
// open the GUI window
//
{
  int i;

  LOGG("", "Gui::open" << VAR(this) << VAR(system_window));

  _ok = false;

  // DtBlkFix: rows shown & size, colours for the skin
  layoutRows();
  makePalette();
  _relayout_requested = false;

  CRect frame_rect(0, 0, rect.right, rect.bottom);

  AEffGUIEditor::open(system_window);

  // build pixel to freq mapping
  _pix_hz.resize(frame_rect.getWidth() - 10);
  BlkFxParam::genPixelToHz(_pix_hz);

  // build pixel to bin range mapping
  for (i = 0; i < BlkFxParam::AUDIO_CHANNELS; i++)
    _pix_bin[i].init(_pix_hz, //
                     blkFx()->getSampleRate(),
                     blkFx()->FFTdata(i) // FFT data buffer
    );

  // DtBlkFix: sliders pick up their images from here when they're created
  for (i = 0; i < 2; i++) {
    DtPopupHSlider::Images::g_bg[i] = _images.slider_bg[i];
    DtPopupHSlider::Images::g_knob[i] = _images.slider_knob[i];
  }

  // temporary bitmap for children to use as an offscreen buffer
  _temp_bm.create(rect.right,
                  max(globHeight(), (int)_images.fx_bg->getHeight()),
                  /*DtBlkFix: scale*/ _scale);
  if (!_temp_bm.ok())
    return false;

  // create main window
  frame = new CFrame(frame_rect, system_window, /*gui editor*/ this);

  // make sure frame doesn't do any erasing because it flickers
  frame->setTransparency(true);

  // position of each control
  CPoint p(0, 0);

  // DtBlkFix: the header (preset & settings)
  if (headHeight() > 0) {
    readUserPresets();
    NewView(_header, frame);
    _header->init(this, CRect(p.x, p.y, p.x + _images.glob_bg->getWidth(), p.y + headHeight()));
    p.y += headHeight();
  }

  // place global controls
  NewView(_glob_ctrl, frame);
  _glob_ctrl->init(/*gui*/ this,
                   /*size*/ CRect(p.x, p.y, p.x + _images.glob_bg->getWidth(), p.y + globHeight()));
  if (!_glob_ctrl->ok())
    return false;
  p.y += globHeight();

  // place spectrograms
  // DtBlkFix: with the settings page on top of them while it's open (they stop drawing then)
  CRect sgram_area(p.x, p.y, p.x + _images.glob_bg->getWidth(), p.y + _images.splash_bg->getHeight());
  for (i = 0; i < 2; i++)
    if (!openSgram(i, &p))
      return false;

  _sgram[0]->linkSgram(_sgram[1]);
  _sgram[1]->linkSgram(_sgram[0]);

  // create fx ctrls
  // DtBlkFix: only for the rows shown, then the "+" row if there's room for another effect
  CRect fx_rect = GetTile(_images.fx_bg, /*num x*/ 1, /*num y*/ 5);
  for (int j = 0; j < (int)_rows.size(); j++) {
    i = _rows[j];
    NewView(_fx_ctrl[i], frame);
    _fx_ctrl[i]->init(/*gui*/ this, /*size*/ Offset(p, fx_rect), i);
    p.y += fx_rect.height();
  }
  if (editableRows() && (int)_rows.size() < BlkFxParam::NUM_FX_SETS) {
    NewView(_add_row, frame);
    _add_row->init(this, Offset(p, fx_rect));
  }
  if (editableRows() && _settings_open) {
    NewView(_settings_page, frame);
    _settings_page->init(this, sgram_area);
  }

  // on top of everything, for typing a preset's name
  if (_header) {
    _click_away = new ClickAway(this, CRect(0, 0, rect.right, rect.bottom),
                                Offset(TopLeft(_header), CastCRect(_header->_save)));
    frame->addView(_click_away);
    _click_away->setActive(false);
  }

  _ok = true;

  // load params from the effect
  for (i = 0; i < BlkFxParam::TOTAL_NUM; i++)
    setParameter(i, blkFx()->getCurrParam(i));

  return true;
}

//-------------------------------------------------------------------------------------------------
void Gui::FFTDataRdy(int a // 0=input data, 1=output data
)
// preconditions:
//   DtBlkFx::_protection is locked
{
  // note that there is a potential race if the gui is open, closed & re-opened during this
  // method but I think that it being closed & reopened so quickly as to cause a problem is
  // unlikely

  if (!_ok)
    return;

  int plan = blkFx()->_plan;
  long samp_pos = blkFx()->_blk_samp_abs;
  long time_fft_n = blkFx()->_time_fft_n;
  if (BlkFxParam::AUDIO_CHANNELS == 1) {
    // mono, input data always goes into upper sgram & output into lower sgram
    if (!_sgram[a]->rdy())
      return;

    _sgram[a]->newData(_pix_bin[/*channel*/ 0].getMap(plan), /*scale*/ 1.0f);
    _sgram[a]->blkDone(samp_pos, time_fft_n);
    return;
  }

  // stereo, check which channels to display
  for (int sgram_i = 0; sgram_i < 2; sgram_i++) {
    if (!_sgram[sgram_i]->rdy())
      continue;

    // convert menu number 0..6 to 0..2
    // input data corresponds to menu values 0..2, output data to 3..5
    int menu_val = (int)(_sgram_menu[sgram_i]->getValue());

    // for safety
    if (!withinRng(menu_val, g_sgram_menu_strings))
      continue;

    // update spectrogram with audio data
    bool update = false;
    for (int ch = 0; ch < 2; ch++) {
      if (g_stereo_ch_menu_map[a][menu_val][ch]) {
        float pwr_scale = 1.0f;
        if (a == 1)
          pwr_scale = blkFx()->_chan[ch].out_pwr_scale;
        _sgram[sgram_i]->newData(_pix_bin[ch].getMap(plan), pwr_scale);
        update = true;
      }
    }

    if (update)
      _sgram[sgram_i]->blkDone(samp_pos, time_fft_n);
  }
}

#if 0
//-------------------------------------------------------------------------------------------------
bool Gui::keysRequired ()
{
	// don't expect keys for now
	//return false;

	if (frame && frame->getEditView()) return true;
	else return false;
}

//-------------------------------------------------------------------------------------------------
long Gui::onKeyDown (VstKeyCode &keyCode)
{
	if (frame && 0 && (keyCode.character >= 'a' && keyCode.character <= 'z'))
	{
		char val[64];
		char modifiers[32];
		strcpy (modifiers, "");
		if (keyCode.modifier & MODIFIER_SHIFT)
			strcpy (modifiers, "Shift+");
		if (keyCode.modifier & MODIFIER_ALTERNATE)
			strcat (modifiers, "Alt+");
		if (keyCode.modifier & MODIFIER_COMMAND)
			strcat (modifiers, "Cmd+");
		if (keyCode.modifier & MODIFIER_CONTROL)
			strcat (modifiers, "Ctrl+");

		sprintf (val, "onKeyDown : '%s%c'", modifiers, (char)(keyCode.character));
		return 1;
	}

	if (frame && (keyCode.virt == VKEY_UP || keyCode.virt == VKEY_DOWN))
	{
		CView *pView = frame->getCurrentView ();
	}
	return -1;
}

//-------------------------------------------------------------------------------------------------
long Gui::onKeyUp (VstKeyCode &keyCode)
{
	if (0 && (keyCode.character >= 'a' && keyCode.character <= 'z'))
	{
		char val[64];
		char modifiers[32];
		strcpy (modifiers, "");
		if (keyCode.modifier & MODIFIER_SHIFT)
			strcpy (modifiers, "Shift+");
		if (keyCode.modifier & MODIFIER_ALTERNATE)
			strcat (modifiers, "Alt+");
		if (keyCode.modifier & MODIFIER_COMMAND)
			strcat (modifiers, "Cmd+");
		if (keyCode.modifier & MODIFIER_CONTROL)
			strcat (modifiers, "Ctrl+");

		sprintf (val, "onKeyUp : '%s%c'", modifiers, (char)(keyCode.character));
		return 1;
	}

	return -1; 
}

#endif

//-------------------------------------------------------------------------------------------------
void Gui::resume()
// preconditions:
//   DtBlkFx::_protection is locked
{
  LOG("", "Gui::resume");
  // called when the plugin will be On
}

//-------------------------------------------------------------------------------------------------
void Gui::suspend()
// preconditions:
//   DtBlkFx::_protection is locked
{
  LOG("", "Gui::suspend");
  if (!_ok)
    return;

  // called when the plugin will be Off
  for (int i = 0; i < 2; i++)
    _sgram[i]->suspend();
}

//-------------------------------------------------------------------------------------------------
void Gui::close()
// virtual, override AEffGUIEditor::close()
// the GUI window is closing
{
  LOGG("", "Gui::close" << VAR(this) << VAR(frame));

  // DtBlkFix: a name being typed is dropped
  if (_name_edit) {
    _name_edit_result = 2;
    endNameEdit();
  }
  _click_away = NULL; // goes with the frame

  _ok = false;

  // assume blkfx hasn't been deleted yet, make sure that we are sync'd with it before going on
  // since it might be currently updating the sgrams (which are about to be deleted)
  {
    ScopeCriticalSection scs(blkFx()->_protect);
  }

  // release these things
  _sgram[0] = NULL;
  _sgram[1] = NULL;
  _add_row = NULL;
  _glob_ctrl = NULL;
  for (int i = 0; i < BlkFxParam::NUM_FX_SETS; i++)
    _fx_ctrl[i] = NULL;

  //
  delete /*AEffGUIEditor::*/ frame;
  frame = 0;

  //
  AEffGUIEditor::close();
}

//-------------------------------------------------------------------------------------------------
void Gui::idle()
// virtual, override AEffGUIEditor::idle()
// this is called regularly by the host app
{
  // LOG("", "Gui::idle");

  // call down (default will trigger repaint of invalid windows)
  AEffGUIEditor::idle();

  if (!_ok)
    return;

  // DtBlkFix: a name typed to save as (Enter or the check mark), unless it would replace a preset
  // and that's not wanted (back to typing), or cancelled
  if (_name_edit && _name_edit_result == 1 && !confirmReplace()) {
    _name_edit_result = 0;
    SetFocus((HWND)_name_edit);
  }
  if (_name_edit && _name_edit_result)
    endNameEdit();

  // if (/*AEffGUIEditor::*/inIdleStuff) return;

  // inject these events so that we can catch the mouse leaving the window
  GenerateMouseMoved(frame);

  // DtBlkFix: an effect that came into use (automation, the host) gets a row
  if (editableRows() && !_relayout_requested) {
    for (int i = 0; i < BlkFxParam::NUM_FX_SETS; i++) {
      if (!_fx_ctrl[i] && fxUsed(i)) {
        requestRelayout();
        break;
      }
    }
  }

  // update the spectrograms (DtBlkFix: not while the settings page is over them: they draw
  // straight onto the window)
  if (_settings_open && _settings_page)
    return;
  CViewDrawContext dc(frame);
  for (int i = 0; i < 2; i++) {
    OffsetDrawContext(&dc, _sgram[i]);
    _sgram[i]->update(&dc);
  }
}

//-------------------------------------------------------------------------------------------------
void Gui::setParameter(long index, float v)
// virtual, override AEffGUIEditor::setParameter()
//
// called by DtBlkFx to update the control's value
{
  // test if the plug is opened
  if (!_ok)
    return;

  BlkFxParam::SplitParamNum p(index);

  if (p.glob_param >= 0)
    _glob_ctrl->setParameter(p.glob_param, v);

  else if (p.fx_param >= 0 && idx_within(p.fx_set, _fx_ctrl) && _fx_ctrl[p.fx_set])
    _fx_ctrl[p.fx_set]->setParameter(p.fx_param, v);
}

//-------------------------------------------------------------------------------------------------
void Gui::valueChanged(CControl* ctrl)
// virtual, override CControlListener
//
// handle sgram menus
{
  if (!_ok)
    return;

  // DtBlkFix: UI size & skin, the listener reopens us
  if (_view_listener && (ctrl->getTag() == SIZE_MENU_ID || ctrl->getTag() == SKIN_MENU_ID)) {
    int sel = (int)ctrl->getValue();
    int scale_pct = _size_pct;
    int skin_idx = _skin_idx;
    if (ctrl->getTag() == SIZE_MENU_ID && idx_within(sel, _scales_pct))
      scale_pct = _scales_pct[sel];
    if (ctrl->getTag() == SKIN_MENU_ID && idx_within(sel, _skin_names))
      skin_idx = sel;
    _view_listener->guiViewChange(scale_pct, skin_idx);
    return;
  }

  // handle the results of spectrogram menus
  //
  int i = ctrl->getTag() - SGRAM_MENU_ID;
  if (i < 0 || i >= 2)
    return;

  // update the spectrogram name with the menu selection
  int sel = (int)_sgram_menu[i]->getValue();

  // update sgram
  if (withinRng(sel, g_sgram_menu_strings))
    _sgram[i]->setName(g_sgram_menu_strings[sel]);
}

//*************************************************************************************************
// DtBlkFix: effect rows
//*************************************************************************************************

//-------------------------------------------------------------------------------------------------
bool Gui::fxUsed(int fx_set)
{
  int offs = BlkFxParam::paramOffs(fx_set);
  for (int i = 0; i < BlkFxParam::NUM_FX_PARAMS; i++)
    if (blkFx()->getCurrParam(offs + i) != 0.0f)
      return true;
  return false;
}

//-------------------------------------------------------------------------------------------------
void Gui::layoutRows()
// fill in _rows and the editor size
{
  _rows.clear();
  for (int i = 0; i < BlkFxParam::NUM_FX_SETS; i++)
    if (!editableRows() || fxUsed(i))
      _rows.push_back(i);

  int n_rows = (int)_rows.size();
  if (editableRows() && n_rows < BlkFxParam::NUM_FX_SETS)
    n_rows++; // "+" row

  rect.right = (VstInt16)_images.glob_bg->getWidth();
  rect.bottom = (VstInt16)(headHeight() + globHeight() + _images.splash_bg->getHeight() +
                           _images.fx_bg->getHeight() / 5 * n_rows);
}

//-------------------------------------------------------------------------------------------------
bool Gui::getRect(ERect** ppRect)
// virtual, override AEffGUIEditor
{
  if (!_ok)
    layoutRows();
  return AEffGUIEditor::getRect(ppRect);
}

//-------------------------------------------------------------------------------------------------
void Gui::requestRelayout()
{
  _relayout_requested = true;
  if (_view_listener)
    _view_listener->guiViewChange(_size_pct, _skin_idx);
}

//-------------------------------------------------------------------------------------------------
void Gui::setFxParams(int fx_set, const float* v)
// set an effect's params as if changed in the editor (the host is told)
{
  int offs = BlkFxParam::paramOffs(fx_set);
  for (int i = 0; i < BlkFxParam::NUM_FX_PARAMS; i++) {
    if (blkFx()->getCurrParam(offs + i) == v[i])
      continue;
    blkFx()->beginEdit(offs + i);
    blkFx()->setParameterAutomated(offs + i, v[i]);
    blkFx()->endEdit(offs + i);
  }
}

//-------------------------------------------------------------------------------------------------
void Gui::addFx()
// add a do-nothing filter (full range at 0dB) after the last effect
{
  enum { N = BlkFxParam::NUM_FX_SETS, P = BlkFxParam::NUM_FX_PARAMS };

  int last = -1;
  for (int i = 0; i < N; i++)
    if (fxUsed(i))
      last = i;

  // the last slot is taken: move the effects up over the unused slots first
  if (last == N - 1) {
    float v[N][P];
    int n = 0;
    for (int i = 0; i < N; i++) {
      if (!fxUsed(i))
        continue;
      for (int j = 0; j < P; j++)
        v[n][j] = blkFx()->getCurrParam(BlkFxParam::paramOffs(i) + j);
      n++;
    }
    if (n == N)
      return; // all 8 in use
    for (int i = 0; i < N; i++) {
      if (i >= n)
        memset(v[i], 0, sizeof(v[i]));
      setFxParams(i, v[i]);
    }
    last = n - 1;
  }

  float add[P];
  add[BlkFxParam::FX_FREQ_A] = 0.0f;
  add[BlkFxParam::FX_FREQ_B] = 1.0f;
  add[BlkFxParam::FX_AMP] = BlkFxParam::getAmpParam0dB();
  add[BlkFxParam::FX_TYPE] = BlkFxParam::getEffectTypeInv(0); // Filter
  add[BlkFxParam::FX_VAL] = 0.0f;
  setFxParams(last + 1, add);

  requestRelayout();
}

//-------------------------------------------------------------------------------------------------
void Gui::removeFx(int fx_set)
// remove an effect: the ones below move up so that the chain stays as shown
{
  enum { N = BlkFxParam::NUM_FX_SETS, P = BlkFxParam::NUM_FX_PARAMS };
  if (fx_set < 0 || fx_set >= N)
    return;

  for (int i = fx_set; i < N; i++) {
    float v[P];
    for (int j = 0; j < P; j++)
      v[j] = i + 1 < N ? blkFx()->getCurrParam(BlkFxParam::paramOffs(i + 1) + j) : 0.0f;
    setFxParams(i, v);
  }

  requestRelayout();
}

//-------------------------------------------------------------------------------------------------
FxAddRow::FxAddRow()
    : CView(CRect(0, 0, 0, 0))
{
  _hover = false;
}

//-------------------------------------------------------------------------------------------------
void FxAddRow::init(Gui* gui, CastCRect rect)
{
  _gui = gui;
  /*CView::*/ size = rect;
  /*CView::*/ mouseableArea = rect;
  _hover = false;
}

//-------------------------------------------------------------------------------------------------
void FxAddRow::draw(CDrawContext* context)
{
  drawRect(context, size);
}

//-------------------------------------------------------------------------------------------------
void FxAddRow::drawRect(CDrawContext* context, const CRect& update_rect)
// an empty effect row (row-selected look when hovered) with a "+" in the middle
{
  setDirty(false);
  CContextRGBA* temp_bm = &_gui->_temp_bm;
  temp_bm->setClipRect(MoveToOrigin(this));

  CRect bg_img_rect = GetTile(_gui->_images.fx_bg, /*num x*/ 1, /*num y*/ 5, 0, 0);
  _gui->_images.fx_bg->blend(/*dest*/ temp_bm,
                             /*dest*/ CPoint(0, 0),
                             /*src rect*/ TileOffset(bg_img_rect, 0, _hover ? 1 : 0),
                             /*alpha*/ 255,
                             /*use src alpha*/ false);

  // a big "+" in the outlined text style of the rest of the editor
  temp_bm->setFont(kNormalFont, /*sz*/ 20, kBoldFace);
  temp_bm->setFillColor(CColorRGB(0, 0, 0));
  temp_bm->setFontColor(_hover ? CColorRGB(0xff, 0x80, 0x80) : CColorRGB(0xff, 0xff, 0xff));
  OutlineDrawString(temp_bm, MoveToOrigin(this), "+", kCenterText);

  CViewDrawContext dc(this);
  temp_bm->blend(&dc, /*dst rect*/ this, /*src point*/ CPoint(0, 0), 255, /*src alpha*/ false);
}

//-------------------------------------------------------------------------------------------------
CMouseEventResult FxAddRow::onMouseDown(CPoint& mouse, const long& buttons)
{
  if (buttons & kLButton)
    _gui->addFx();
  return kMouseEventHandled;
}

//-------------------------------------------------------------------------------------------------
CMouseEventResult FxAddRow::onMouseEntered(CPoint& mouse, const long& buttons)
{
  _hover = true;
  setDirty();
  return kMouseEventHandled;
}

//-------------------------------------------------------------------------------------------------
CMouseEventResult FxAddRow::onMouseExited(CPoint& mouse, const long& buttons)
{
  _hover = false;
  setDirty();
  return kMouseEventHandled;
}

//*************************************************************************************************
// DtBlkFix: the header
//*************************************************************************************************

// where things are in the header (view units, the header is 410 x 22): the preset's number, its
// name (a list), previous & next, save, and the gear at the right
static const CRect g_head_num(4, 3, 42, 19), g_head_name(45, 3, 223, 19),
    g_head_prev(226, 3, 244, 19), g_head_next(247, 3, 265, 19), g_head_save(268, 3, 286, 19);
static const int HEAD_GEAR_W = 20;

//-------------------------------------------------------------------------------------------------
// DtBlkFix: the settings page
//-------------------------------------------------------------------------------------------------

// rows of the page (view units, relative to it): label at the left, the value's box beside it
static const int PAGE_ROWS = 2, PAGE_ROW_DY = 34, PAGE_ROW_H = 20;
static const int PAGE_LABEL_X = 110, PAGE_BOX_X0 = 160, PAGE_BOX_X1 = 300;
// the credits: one line at the bottom
static const int PAGE_CREDIT_BOTTOM = 8, PAGE_CREDIT_H = 14;

static CRect PageBox(int row, int page_h)
// the rows centred in the page
{
  int y = (page_h - (PAGE_ROWS - 1) * PAGE_ROW_DY - PAGE_ROW_H) / 2 + row * PAGE_ROW_DY;
  return CRect(PAGE_BOX_X0, y, PAGE_BOX_X1, y + PAGE_ROW_H);
}

// the credits; the names link to the original's page, the x64 port's source and the refresh's
// author
struct CreditPart {
  const char* str;
  int link; // -1 for plain text
};
static const CreditPart g_credits[] = {
    {"DtBlkFx by ", -1},      {"Darrell Tam", 0}, {" \xb7 x64 port by ", -1},
    {"Dan Smith", 1},         {" \xb7 refreshed by ", -1}, {"kadspace", 2}};
static const int CREDIT_PARTS = sizeof(g_credits) / sizeof(g_credits[0]);
static const char* g_credit_url[3] = {"https://www.kvraudio.com/product/dtblkfx_by_darrell_tam",
                                      "https://github.com/dozius/DtBlkFx",
                                      "https://soundcloud.com/kadspace"};

SettingsPage::SettingsPage()
    : CViewContainer(CRect(), /*frame*/ NULL, /*background*/ NULL)
{
  _link_hover = -1;
  for (int i = 0; i < 3; i++)
    _link[i] = CRect(0, 0, 0, 0);
}

void SettingsPage::layoutCredits(CDrawContext* context)
{
  context->setFont(kNormalFont, /*sz*/ 10, kNormalFace);
  float total = 0.0f;
  for (int i = 0; i < CREDIT_PARTS; i++) {
    _part_w[i] = (float)StringWidth(context, g_credits[i].str);
    total += _part_w[i];
  }
  _credit_y = getHeight() - PAGE_CREDIT_BOTTOM - PAGE_CREDIT_H;
  float x = ((float)getWidth() - total) * 0.5f;
  for (int i = 0; i < CREDIT_PARTS; i++) {
    _part_x[i] = x;
    if (g_credits[i].link >= 0)
      _link[g_credits[i].link] =
          CRect(RndToInt(x), _credit_y, RndToInt(x + _part_w[i]), _credit_y + PAGE_CREDIT_H);
    x += _part_w[i];
  }
}

int SettingsPage::linkAt(const CPoint& local) const
{
  for (int i = 0; i < 3; i++)
    if (local.isInside(_link[i]))
      return i;
  return -1;
}

void SettingsPage::setLinkHover(int link)
{
  if (link == _link_hover)
    return;
  _link_hover = link;
  if (getFrame())
    getFrame()->setCursor(link >= 0 ? kCursorHand : kCursorDefault);
  invalid();
}

CView* SettingsPage::getViewAt(const CPoint& where, bool deep) const
// where: in our parent's coordinates
{
  CPoint local = where;
  local.offset(-size.left, -size.top);
  if (linkAt(local) >= 0)
    return (CView*)this;
  return CViewContainer::getViewAt(where, deep);
}

CMouseEventResult SettingsPage::onMouseDown(CPoint& where, const long& buttons)
// where: in our parent's coordinates
{
  CPoint local = where;
  local.offset(-size.left, -size.top);
  int i = linkAt(local);
  if (i >= 0 && (buttons & kLButton)) {
    if (_gui->_view_listener)
      _gui->_view_listener->guiOpenUrl(g_credit_url[i]);
    return kMouseEventHandled;
  }
  return CViewContainer::onMouseDown(where, buttons);
}

CMouseEventResult SettingsPage::onMouseMoved(CPoint& where, const long& buttons)
// where: relative to us when the frame sends it for the view under the mouse, in our parent's
// coordinates when it's for a drag that started on one of our menus
{
  if (buttons & (kLButton | kRButton | kMButton))
    return CViewContainer::onMouseMoved(where, buttons);
  setLinkHover(linkAt(where));
  return kMouseEventHandled;
}

CMouseEventResult SettingsPage::onMouseEntered(CPoint& where, const long& buttons)
// where: relative to us
{
  setLinkHover(linkAt(where));
  return CViewContainer::onMouseEntered(where, buttons);
}

CMouseEventResult SettingsPage::onMouseExited(CPoint& where, const long& buttons)
{
  setLinkHover(-1);
  return CViewContainer::onMouseExited(where, buttons);
}

//-------------------------------------------------------------------------------------------------
void SettingsPage::init(Gui* gui, CastCRect rect)
{
  /*CView::*/ size = rect;
  /*CView::*/ mouseableArea = rect;
  _gui = gui;
  CharArray<32> str;
  static const long tags[2] = {SIZE_MENU_ID, SKIN_MENU_ID};
  for (int i = 0; i < 2; i++) {
    _menu[i].New();
    _menu[i]->setSize(PageBox(i, getHeight()));
    _menu[i]->setTag(tags[i]);
    _menu[i]->setListener(_gui); // Gui::valueChanged applies it
  }
  int scale_pct = _gui->_size_pct, curr = -1;
  for (int j = 0; j < (int)_gui->_scales_pct.size(); j++) {
    str << _gui->_scales_pct[j] << "%";
    _menu[0]->addEntry(str, j);
    if (_gui->_scales_pct[j] == scale_pct)
      curr = j;
  }
  _menu[0]->setCurrent(curr);
  for (int j = 0; j < (int)_gui->_skin_names.size(); j++)
    _menu[1]->addEntry(_gui->_skin_names[j].c_str(), j);
  _menu[1]->setCurrent(_gui->_skin_idx);
  for (int i = 0; i < 2; i++)
    AddView(_menu[i], this);
  layoutCredits(&_gui->_temp_bm);
}

//-------------------------------------------------------------------------------------------------
void SettingsPage::draw(CDrawContext* context)
{
  drawRect(context, size);
}

//-------------------------------------------------------------------------------------------------
void SettingsPage::drawRect(CDrawContext* context, const CRect& update_rect_)
// straight onto the window (in its coordinates): the page is plain, so it doesn't flicker
{
  CRect update_rect = Bound(update_rect_, this);
  setDirty(false);
  const GuiPalette& pal = _gui->_palette;
  CPoint o = TopLeft(this);
  int w = getWidth(), h = getHeight();
  context->setClipRect(update_rect);

  // the global controls' plain background
  CContextRGBA* bg = _gui->_images.glob_bg;
  for (int y = 0; y < h; y += 5)
    bg->blend(context, Offset(o, CRect(0, y, w, std::min(y + 5, h))), CPoint(0, 21), 255, false);

  const char* labels[2] = {"Size", "Skin"};
  CharArray<32> value;
  for (int i = 0; i < 2; i++) {
    CRect r = Offset(o, PageBox(i, h));
    bool hot = _menu[i]->getState() != _menu[i]->INACTIVE;
    context->setFont(kNormalFont, /*sz*/ 11, kNormalFace);
    context->setFontColor(pal.label);
    context->drawString(labels[i], CRect(o.x + PAGE_LABEL_X, r.top, r.left - 6, r.bottom), 0, kLeftText);
    DrawBox(context, r, pal.box, hot ? pal.hover : pal.box_line);
    if (i == 0)
      value << _gui->_size_pct << "%";
    else
      value << (idx_within(_gui->_skin_idx, _gui->_skin_names)
                    ? _gui->_skin_names[_gui->_skin_idx].c_str()
                    : "");
    context->setFont(kNormalFont, /*sz*/ 11, kBoldFace);
    context->setFontColor(hot ? pal.hover : pal.value);
    context->drawString(value, CRect(r.left + 8, r.top, r.right - 14, r.bottom), 0, kLeftText);
    DrawArrow(context, (float)r.right - 8.0f, (float)(r.top + r.bottom) * 0.5f, 7.0f, 0,
              hot ? pal.hover : pal.label);
  }

  // the credits, the links blue and underlined while they have the mouse
  layoutCredits(context);
  int y = o.y + _credit_y;
  for (int i = 0; i < CREDIT_PARTS; i++) {
    bool link = g_credits[i].link >= 0, hot = link && g_credits[i].link == _link_hover;
    CRect r(RndToInt(o.x + _part_x[i]), y, RndToInt(o.x + _part_x[i] + _part_w[i]) + 2, y + PAGE_CREDIT_H);
    context->setFontColor(link ? pal.link : pal.label);
    context->drawString(g_credits[i].str, r, 0, kLeftText);
    if (hot) {
      context->setFrameColor(pal.link);
      context->moveTo(CPoint(r.left, r.bottom - 1));
      context->lineTo(CPoint(r.right - 2, r.bottom - 1));
    }
  }
}

//-------------------------------------------------------------------------------------------------
HeaderButton::HeaderButton(HeaderCtrl* header, int step)
    : CView(CRect(0, 0, 0, 0))
{
  _header = header;
  _step = step;
  _hover = false;
}

void HeaderButton::setSize(CastCRect r)
{
  /*CView::*/ size = r;
  /*CView::*/ mouseableArea = r;
}

CMouseEventResult HeaderButton::onMouseDown(CPoint& mouse, const long& buttons)
{
  if (buttons & kLButton) {
    if (_step == 2 && _header->_gui->_name_edit)
      _header->_gui->_name_edit_result = 1;
    else if (_step == 2)
      _header->_gui->startNameEdit();
    else if (_step)
      _header->step(_step);
    else
      _header->_gui->toggleSettings();
  }
  return kMouseEventHandled;
}

CMouseEventResult HeaderButton::onMouseEntered(CPoint& mouse, const long& buttons)
{
  _hover = true;
  setDirty();
  return kMouseEventHandled;
}

CMouseEventResult HeaderButton::onMouseExited(CPoint& mouse, const long& buttons)
{
  _hover = false;
  setDirty();
  return kMouseEventHandled;
}

//-------------------------------------------------------------------------------------------------
HeaderCtrl::HeaderCtrl()
    : CViewContainer(CRect(), /*frame*/ NULL, /*background*/ NULL)
{
  _num_presets = 0;
}

//-------------------------------------------------------------------------------------------------
bool HeaderCtrl::divider(int program)
// the factory presets have "--------" programs between groups
{
  char name[256] = {0};
  _gui->blkFx()->getProgramNameIndexed(0, program, name);
  if (!name[0])
    return false;
  for (const char* c = name; *c; c++)
    if (*c != '-')
      return false;
  return true;
}

//-------------------------------------------------------------------------------------------------
void HeaderCtrl::init(Gui* gui, CastCRect rect)
{
  /*CView::*/ size = rect;
  /*CView::*/ mouseableArea = rect;
  _gui = gui;
  CRect r = MoveToOrigin(rect);

  _prev.setNew(new HeaderButton(this, -1));
  _prev->setSize(g_head_prev);
  AddView(_prev, this);
  _next.setNew(new HeaderButton(this, +1));
  _next->setSize(g_head_next);
  AddView(_next, this);

  _save.setNew(new HeaderButton(this, 2));
  _save->setSize(g_head_save);
  AddView(_save, this);

  // the list: the factory presets (dividers as separators), the user presets, then the last
  // program, which resets the current one
  DtBlkFx* fx = _gui->blkFx();
  int n = (int)fx->getNumPrograms();
  _num_presets = std::max(n - 1, 1);
  _preset_menu.New();
  _preset_menu->setSize(g_head_name);
  _preset_menu->setListener(this);
  _entry.clear();
  int curr = -1;
  for (int i = 0; i < _num_presets; i++) {
    char name[256] = {0};
    fx->getProgramNameIndexed(0, i, name);
    bool div = divider(i);
    _preset_menu->addEntry(div ? "-" : name);
    _entry.push_back(div ? -1 : i);
    if (i == fx->getProgram() && _gui->_user_preset < 0)
      curr = (int)_entry.size() - 1;
  }
  if (!_gui->_user_presets.empty()) {
    if (!divider(_num_presets - 1)) {
      _preset_menu->addEntry("-");
      _entry.push_back(-1);
    }
    _preset_menu->addEntry(kMenuTitle "User");
    _entry.push_back(-1);
    for (int k = 0; k < (int)_gui->_user_presets.size(); k++) {
      _preset_menu->addEntry(_gui->_user_presets[k].name.c_str());
      _entry.push_back(-(k + 2));
      if (k == _gui->_user_preset)
        curr = (int)_entry.size() - 1;
    }
  }
  if (n > _num_presets) {
    _preset_menu->addEntry("-");
    _entry.push_back(-1);
    _preset_menu->addEntry("Reset this preset");
    _entry.push_back(RESET_ENTRY);
  }
  _preset_menu->setCurrent(curr);
  AddView(_preset_menu, this);

  _gear.setNew(new HeaderButton(this, 0));
  _gear->setSize(CRect(r.right - 4 - HEAD_GEAR_W, 3, r.right - 4, 19));
  AddView(_gear, this);
}

//-------------------------------------------------------------------------------------------------
std::vector<int> HeaderCtrl::bank()
{
  std::vector<int> b;
  for (int i = 0; i < _num_presets; i++)
    if (!divider(i))
      b.push_back(i);
  for (int k = 0; k < (int)_gui->_user_presets.size(); k++)
    b.push_back(-(k + 1));
  return b;
}

int HeaderCtrl::bankPos()
{
  std::vector<int> b = bank();
  int want = _gui->_user_preset >= 0 ? -(_gui->_user_preset + 1) : _gui->blkFx()->getProgram();
  for (int i = 0; i < (int)b.size(); i++)
    if (b[i] == want)
      return i;
  return -1;
}

//-------------------------------------------------------------------------------------------------
void HeaderCtrl::step(int dir)
{
  std::vector<int> b = bank();
  if (b.empty())
    return;
  int n = (int)b.size(), pos = bankPos();
  pos = pos < 0 ? 0 : (pos + dir + n) % n;
  if (b[pos] >= 0)
    _gui->selectProgram(b[pos]);
  else
    _gui->loadUserPreset(-b[pos] - 1);
}

//-------------------------------------------------------------------------------------------------
void HeaderCtrl::valueChanged(CControl* ctrl)
{
  if (ctrl != _preset_menu)
    return;
  int sel = (int)ctrl->getValue();
  if (sel < 0 || sel >= (int)_entry.size())
    return;
  int what = _entry[sel];
  if (what >= 0)
    _gui->selectProgram(what);
  else if (what == RESET_ENTRY) // reset the current program to its factory settings
    _gui->selectProgram(_num_presets);
  else if (what <= -2)
    _gui->loadUserPreset(-what - 2);
}

//-------------------------------------------------------------------------------------------------
void HeaderCtrl::draw(CDrawContext* context)
{
  drawRect(context, size);
}

//-------------------------------------------------------------------------------------------------
void HeaderCtrl::drawRect(CDrawContext* context, const CRect& update_rect_)
{
  CRect update_rect = Bound(update_rect_, this);
  setDirty(false);
  CContextRGBA* temp_bm = &_gui->_temp_bm;
  CRect rel_update_rect = Offset(-TopLeft(this), update_rect);
  temp_bm->setClipRect(rel_update_rect);
  const GuiPalette& pal = _gui->_palette;

  // the global controls' plain background
  CContextRGBA* bg = _gui->_images.glob_bg;
  int w = getWidth(), h = getHeight();
  for (int y = 0; y < h; y += 5)
    bg->blend(temp_bm, CRect(0, y, w, std::min(y + 5, h)), CPoint(0, 21), 255, false);

  // the preset's number
  int pos = bankPos();
  CharArray<32> num;
  if (pos >= 0)
    num << (pos + 1) << "/" << (int)bank().size();
  else
    num << "-";
  DrawBox(temp_bm, g_head_num, pal.box, pal.box_line);
  temp_bm->setFont(kNormalFont, /*sz*/ 11, kNormalFace);
  temp_bm->setFontColor(pal.label);
  temp_bm->drawString(num, g_head_num, 0, kCenterText);

  // its name, with a down arrow for the list
  bool name_hot = _preset_menu->getState() != _preset_menu->INACTIVE;
  CRect r = g_head_name;
  DrawBox(temp_bm, r, pal.box, name_hot ? pal.hover : pal.box_line);
  char name[256] = {0};
  _gui->blkFx()->getProgramName(name);
  temp_bm->setFont(kNormalFont, /*sz*/ 11, kBoldFace);
  temp_bm->setFontColor(name_hot ? pal.hover : pal.value);
  temp_bm->drawString(name, CRect(r.left + 6, r.top, r.right - 14, r.bottom), 0, kLeftText);
  DrawArrow(temp_bm, (float)r.right - 8.0f, (float)(r.top + r.bottom) * 0.5f, 7.0f, 0,
            name_hot ? pal.hover : pal.label);

  // previous & next
  for (int i = 0; i < 2; i++) {
    HeaderButton* b = i ? _next : _prev;
    CRect br = i ? g_head_next : g_head_prev;
    DrawBox(temp_bm, br, pal.box, b->_hover ? pal.hover : pal.box_line);
    DrawArrow(temp_bm,
              (float)(br.left + br.right) * 0.5f,
              (float)(br.top + br.bottom) * 0.5f,
              7.0f,
              i ? +1 : -1,
              b->_hover ? pal.hover : pal.value);
  }

  // save: a floppy disk
  {
    CRect sr = g_head_save;
    bool hot = _save->_hover || _gui->_name_edit;
    CColor c = hot ? pal.hover : pal.value;
    DrawBox(temp_bm, sr, pal.box, hot ? pal.hover : pal.box_line);
    int cx = (sr.left + sr.right) / 2, cy = (sr.top + sr.bottom) / 2;
    if (_gui->_name_edit) // a check mark while a name is typed: click it to save
      DrawCheck(temp_bm, (float)(sr.left + sr.right) * 0.5f, (float)(sr.top + sr.bottom) * 0.5f, 11.0f, c);
    else {
      // body, the shutter's slot at the top (off to the right) and the label at the bottom
      DrawBox(temp_bm, CRect(cx - 5, cy - 5, cx + 5, cy + 5), c, c, 1);
      DrawBox(temp_bm, CRect(cx - 1, cy - 5, cx + 3, cy - 2), pal.box, pal.box, 0);
      DrawBox(temp_bm, CRect(cx - 3, cy + 1, cx + 3, cy + 4), pal.box, pal.box, 0);
    }
  }

  // the gear (lit while the settings page is open)
  CRect gr = CRect(w - 4 - HEAD_GEAR_W, 3, w - 4, 19);
  bool gear_hot = _gear->_hover || _gui->_settings_open;
  DrawBox(temp_bm, gr, pal.box, gear_hot ? pal.hover : pal.box_line);
  DrawGear(temp_bm,
           (float)(gr.left + gr.right) * 0.5f,
           (float)(gr.top + gr.bottom) * 0.5f,
           11.0f,
           gear_hot ? pal.hover : pal.value,
           pal.box);

  temp_bm->blend(context, update_rect, rel_update_rect, 255, false);
}
