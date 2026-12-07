#include "pch.h"
#include "framework.h"
#include "Resource.h"

#include <wrl.h>
#include <WebView2.h>
#include <dwmapi.h>
#include <shlobj.h>
#include <string>
#include <vector>
#include <fstream>
#include <algorithm>
#include <memory>
#include <cwctype>

#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "ole32.lib")

using namespace Microsoft::WRL;

struct BrowserTab {
    int id = 0;
    std::wstring title = L"Новая вкладка";
    std::wstring url = L"";
    bool pinned = false;
    bool isHome = true;
    bool canGoBack = false;
    bool canGoForward = false;
    bool isLoading = false;
    bool isSuspended = false;
    ComPtr<ICoreWebView2Controller> controller;
    ComPtr<ICoreWebView2> webview;
};

// Глобальные переменные
HINSTANCE hInst;
HWND g_hWnd = nullptr;
const WCHAR* szTitle = L"GitiNext";
const WCHAR* szWindowClass = L"GitiNextWindowClass";

ComPtr<ICoreWebView2Environment> g_env;
ComPtr<ICoreWebView2Controller> g_uiController;
ComPtr<ICoreWebView2> g_uiWebview;

std::vector<std::shared_ptr<BrowserTab>> g_tabs;
int g_activeTabId = 0;
int g_nextTabId = 1;
bool g_uiReady = false;
bool g_overlayOpen = false;
bool g_lastSiteVisible = false;
int g_topBarHeight = 96;

// Нативные настройки движка
double g_zoomFactor = 1.0;
bool g_forceDark = false;
bool g_adBlockEnabled = true;
bool g_dntEnabled = true;
bool g_jsEnabled = true;
bool g_devToolsEnabled = true;
bool g_ctxMenuEnabled = true;
bool g_sleepTabs = false;
std::wstring g_userAgentMode = L"desktop";
int g_blockedCount = 0;
ULONGLONG g_lastBlockedPush = 0;

static const wchar_t* AD_PATTERNS[] = {
    L"doubleclick.net", L"googlesyndication.com", L"googleadservices.com",
    L"google-analytics.com", L"googletagmanager.com", L"adservice.google",
    L"mc.yandex.ru", L"an.yandex.ru", L"yastatic.net/pcode/adfox",
    L"taboola.com", L"outbrain.com", L"criteo.com", L"adnxs.com",
    L"facebook.net/en_US/fbevents", L"scorecardresearch.com", L"mgid.com",
    L"popads.net", L"propellerads.com", L"adsrvr.org", L"zedo.com"
};

ATOM                MyRegisterClass(HINSTANCE hInstance);
BOOL                InitInstance(HINSTANCE, int);
LRESULT CALLBACK    WndProc(HWND, UINT, WPARAM, LPARAM);
void                ApplyBackdrop(HWND hWnd, int backdropType);
void                ApplyWindowCorners(HWND hWnd, int pref);
void                ApplyWindowBorderColor(HWND hWnd, const std::wstring& hex);
void                ApplyTopMost(HWND hWnd, bool topMost);
void                ApplyEngineSettingsToTab(std::shared_ptr<BrowserTab> tab);
void                ApplyEngineSettingsToAll();
void                UpdateLayout();
void                SyncUiState();
void                PushBlockedCount(bool force = false);
void                CreateNewTab(const std::wstring& url, bool activate, bool pinned = false, const std::wstring& customTitle = L"");
void                SelectTab(int tabId);
void                CloseTab(int tabId);
void                TogglePinTab(int tabId);
void                NavigateActiveTab(const std::wstring& url);
void                CreateTabWebView(std::shared_ptr<BrowserTab> tab, const std::wstring& initialUrl);
void                HandleUiMessage(const std::wstring& msg);
std::wstring        GetFullUiHtml();
std::wstring        PrepareUiFolder();

// ============================================================================
// HTML / CSS / JS интерфейса Liquid Glass Pro (GitiNext)
// ============================================================================

static const wchar_t* HTML_PART_1 = LR"HTML(<!DOCTYPE html>
<html lang="ru">
<head>
<meta charset="UTF-8">
<style>
:root {
  --chrome-h: 96px;
  --glass-blur: 26px;
  --glass-sat: 190%;
  --glass-alpha: 0.11;
  --specular-alpha: 0.44;
  --radius: 18px;
  --ui-scale: 1;
  --anim-mult: 1;
  --tint-alpha: 0.46;

  --text: #f3f7ff;
  --text-dim: rgba(232, 240, 255, 0.65);
  --accent: #66b8ff;
  --accent-rgb: 102, 184, 255;
  --orb-1: rgba(56, 139, 253, 0.34);
  --orb-2: rgba(168, 85, 247, 0.28);
  --orb-3: rgba(34, 211, 238, 0.24);
  --tint-rgb: 12, 16, 26;
  --border-rgb: 255, 255, 255;
}

body.theme-aurora   { --orb-1: rgba(45,212,191,0.34); --orb-2: rgba(99,102,241,0.30); --orb-3: rgba(16,185,129,0.24); --tint-rgb: 9,21,25; }
body.theme-sunset   { --orb-1: rgba(244,114,182,0.34); --orb-2: rgba(251,146,60,0.30); --orb-3: rgba(192,132,252,0.25); --tint-rgb: 26,13,22; }
body.theme-cyber    { --orb-1: rgba(236,72,153,0.36); --orb-2: rgba(6,182,212,0.34); --orb-3: rgba(139,92,246,0.28); --tint-rgb: 13,9,26; }
body.theme-emerald  { --orb-1: rgba(16,185,129,0.32); --orb-2: rgba(52,211,153,0.26); --orb-3: rgba(20,184,166,0.25); --tint-rgb: 8,22,17; }
body.theme-obsidian { --orb-1: rgba(148,163,184,0.16); --orb-2: rgba(71,85,105,0.18); --orb-3: rgba(100,116,139,0.14); --tint-rgb: 9,10,14; }
body.theme-crystal  {
  --text: #111827; --text-dim: rgba(17,24,39,0.62);
  --orb-1: rgba(96,165,250,0.30); --orb-2: rgba(244,114,182,0.24); --orb-3: rgba(129,140,248,0.24);
  --tint-rgb: 235,242,252; --border-rgb: 255,255,255;
}

body.no-anim *, body.no-anim *::before, body.no-anim *::after {
  animation-duration: 0.001ms !important;
  animation-iteration-count: 1 !important;
  transition-duration: 0.001ms !important;
}

body.site-open #liquid-bg,
body.site-open #wallpaper-layer { display: none !important; }

* { box-sizing: border-box; margin: 0; padding: 0; user-select: none; }
html, body {
  width: 100%; height: 100%; overflow: hidden;
  font-family: "Segoe UI Variable", "Segoe UI", system-ui, sans-serif;
  font-size: calc(14px * var(--ui-scale));
  color: var(--text);
  background: rgba(var(--tint-rgb), var(--tint-alpha));
}

#top-resize-handle {
  position: fixed; top: 0; left: 0; right: 0; height: 5px;
  z-index: 120; cursor: ns-resize;
}
body.maximized #top-resize-handle { display: none; }

#wallpaper-layer {
  position: fixed; inset: 0; z-index: 0; pointer-events: none;
  background-size: cover; background-position: center;
  opacity: 0; transition: opacity calc(0.45s * var(--anim-mult));
}
#liquid-bg {
  position: fixed; inset: 0; z-index: 1; overflow: hidden; pointer-events: none;
  contain: strict;
}
.orb {
  position: absolute; border-radius: 50%; filter: blur(68px);
  will-change: transform; opacity: 0.9; transform: translateZ(0);
}
.orb-1 {
  width: 46vw; height: 46vw; left: -10vw; top: -12vw;
  background: radial-gradient(circle, var(--orb-1), transparent 70%);
  animation: orbFloat1 calc(18s * var(--anim-mult)) ease-in-out infinite alternate;
}
.orb-2 {
  width: 42vw; height: 42vw; right: -8vw; bottom: -14vw;
  background: radial-gradient(circle, var(--orb-2), transparent 70%);
  animation: orbFloat2 calc(22s * var(--anim-mult)) ease-in-out infinite alternate;
}
.orb-3 {
  width: 32vw; height: 32vw; left: 36vw; top: 28vh;
  background: radial-gradient(circle, var(--orb-3), transparent 70%);
  animation: orbFloat3 calc(15s * var(--anim-mult)) ease-in-out infinite alternate;
}
body.no-orbs #liquid-bg { display: none; }

@keyframes orbFloat1 {
  0%   { transform: translate3d(0, 0, 0) scale(1); }
  50%  { transform: translate3d(12vw, 8vh, 0) scale(1.14); }
  100% { transform: translate3d(4vw, 18vh, 0) scale(0.92); }
}
@keyframes orbFloat2 {
  0%   { transform: translate3d(0, 0, 0) scale(1); }
  50%  { transform: translate3d(-14vw, -10vh, 0) scale(1.16); }
  100% { transform: translate3d(-6vw, -20vh, 0) scale(0.94); }
}
@keyframes orbFloat3 {
  0%   { transform: translate3d(0, 0, 0) scale(0.95); }
  50%  { transform: translate3d(-10vw, 12vh, 0) scale(1.2); }
  100% { transform: translate3d(11vw, -8vh, 0) scale(1); }
}

.glass {
  position: relative;
  overflow: hidden;
  background: linear-gradient(
    150deg,
    rgba(255, 255, 255, calc(var(--glass-alpha) * 1.9)),
    rgba(255, 255, 255, calc(var(--glass-alpha) * 0.45))
  );
  backdrop-filter: blur(var(--glass-blur)) saturate(var(--glass-sat));
  -webkit-backdrop-filter: blur(var(--glass-blur)) saturate(var(--glass-sat));
  border: 1px solid rgba(var(--border-rgb), calc(var(--glass-alpha) * 2.1));
  box-shadow:
    inset 0 1px 0 rgba(255, 255, 255, var(--specular-alpha)),
    inset 0 -1px 0 rgba(0, 0, 0, 0.16),
    0 8px 24px rgba(0, 0, 0, 0.22);
}

.glare::before {
  content: "";
  position: absolute; inset: 0; pointer-events: none; z-index: 1;
  background: radial-gradient(
    150px circle at var(--mx, -200px) var(--my, -200px),
    rgba(255, 255, 255, calc(var(--specular-alpha) * 0.55)),
    transparent 65%
  );
  opacity: 0;
  transition: opacity calc(0.22s * var(--anim-mult));
}
body:not(.no-glare) .glare:hover::before { opacity: 1; }

.ripple-wave {
  position: absolute; border-radius: 50%; pointer-events: none; z-index: 3;
  background: radial-gradient(circle, rgba(255,255,255,0.45), rgba(var(--accent-rgb), 0.15) 60%, transparent);
  transform: scale(0);
  animation: rippleAnim calc(0.5s * var(--anim-mult)) cubic-bezier(0.2, 0.8, 0.2, 1) forwards;
}
@keyframes rippleAnim { to { transform: scale(3.1); opacity: 0; } }
)HTML";

static const wchar_t* HTML_PART_2 = LR"HTML(
#chrome {
  height: var(--chrome-h);
  padding: 7px 12px 8px;
  display: flex;
  flex-direction: column;
  justify-content: space-between;
  border-bottom: 1px solid rgba(255,255,255,0.14);
  position: relative;
  z-index: 20;
  background: linear-gradient(180deg, rgba(255,255,255,0.06), rgba(255,255,255,0.01));
}
body.compact #chrome { padding: 5px 10px 5px; }

#load-bar {
  position: absolute; left: 0; right: 0; bottom: 0; height: 2.5px;
  overflow: hidden; opacity: 0; pointer-events: none;
  transition: opacity calc(0.25s * var(--anim-mult));
}
#load-bar.active { opacity: 1; }
#load-bar::after {
  content: ""; position: absolute; top: 0; bottom: 0; width: 42%;
  background: linear-gradient(90deg, transparent, var(--accent), #fff, var(--accent), transparent);
  box-shadow: 0 0 12px var(--accent);
  animation: loadSlide calc(1.15s * var(--anim-mult)) cubic-bezier(0.4, 0, 0.2, 1) infinite;
}
body.no-loadbar #load-bar { display: none; }
@keyframes loadSlide { 0% { left: -45%; } 100% { left: 105%; } }

#top-row {
  height: 36px; display: flex; align-items: center; gap: 10px;
}
body.compact #top-row { height: 30px; gap: 8px; }

#mac-controls {
  display: flex; align-items: center; gap: 8px;
  padding: 0 6px 0 2px; flex-shrink: 0;
}
.mac-btn {
  width: 13px; height: 13px; border-radius: 50%; border: 1px solid rgba(0,0,0,0.25);
  display: flex; align-items: center; justify-content: center;
  cursor: pointer; position: relative; padding: 0;
  transition: transform calc(0.2s * var(--anim-mult)) cubic-bezier(0.34, 1.56, 0.64, 1), filter 0.15s, background 0.2s;
  box-shadow: inset 0 1px 1px rgba(255,255,255,0.45), 0 1px 4px rgba(0,0,0,0.28);
}
.mac-btn svg {
  width: 8px; height: 8px; opacity: 0; stroke-width: 2; stroke-linecap: round;
  transition: opacity calc(0.14s * var(--anim-mult));
}
#mac-controls:hover .mac-btn svg { opacity: 1; }
.mac-btn:hover { transform: scale(1.14); }
.mac-btn:active { transform: scale(0.9); filter: brightness(0.84); }

.mac-close { background: #ff5f57; border-color: #e0443e; color: #5c0000; }
.mac-min   { background: #febc2e; border-color: #d89e24; color: #7a4700; }
.mac-max   { background: #28c840; border-color: #1aab29; color: #004d0a; }

body.unfocused #mac-controls:not(:hover) .mac-btn {
  background: rgba(255, 255, 255, 0.22);
  border-color: rgba(255, 255, 255, 0.25);
  box-shadow: none;
}

#tab-strip {
  flex: 1; min-width: 0; height: 100%;
  display: flex; align-items: center; gap: 6px;
  overflow-x: auto; scrollbar-width: none;
}
body.compact #tab-strip { gap: 4px; }
#tab-strip::-webkit-scrollbar { display: none; }

#drag-spacer {
  flex: 1 0 42px; height: 100%; min-width: 42px;
}

@keyframes tabPopIn {
  0%   { opacity: 0; transform: translateY(8px) scale(0.82); max-width: 0; min-width: 0; padding: 0; }
  100% { opacity: 1; transform: translateY(0) scale(1); }
}

.tab {
  height: 32px; min-width: 112px; max-width: 215px; flex: 0 1 180px;
  padding: 0 8px 0 10px; border-radius: calc(var(--radius) * 0.9);
  display: flex; align-items: center; gap: 7px; cursor: pointer;
  background: rgba(255,255,255,0.055); border: 1px solid rgba(255,255,255,0.10);
  color: var(--text-dim); position: relative; overflow: hidden;
  contain: layout style;
  transition:
    background calc(0.2s * var(--anim-mult)),
    border-color calc(0.2s * var(--anim-mult)),
    transform calc(0.26s * var(--anim-mult)) cubic-bezier(0.34, 1.56, 0.64, 1),
    box-shadow calc(0.22s * var(--anim-mult)),
    color calc(0.16s * var(--anim-mult)),
    opacity calc(0.22s * var(--anim-mult)),
    max-width calc(0.24s * var(--anim-mult)) cubic-bezier(0.4, 0, 0.2, 1),
    min-width calc(0.24s * var(--anim-mult)) cubic-bezier(0.4, 0, 0.2, 1),
    flex-basis calc(0.24s * var(--anim-mult)) cubic-bezier(0.4, 0, 0.2, 1),
    padding calc(0.24s * var(--anim-mult)) cubic-bezier(0.4, 0, 0.2, 1),
    margin calc(0.24s * var(--anim-mult)) cubic-bezier(0.4, 0, 0.2, 1);
}
body.compact .tab { height: 28px; }
.tab.is-new { animation: tabPopIn calc(0.3s * var(--anim-mult)) cubic-bezier(0.34, 1.56, 0.64, 1); }

.tab.closing {
  pointer-events: none;
  opacity: 0 !important;
  transform: scale(0.72) translateY(5px) !important;
  min-width: 0 !important;
  max-width: 0 !important;
  flex: 0 0 0px !important;
  padding-left: 0 !important;
  padding-right: 0 !important;
  margin-left: -3px !important;
  margin-right: -3px !important;
  border-width: 0 !important;
}

.tab:hover { background: rgba(255,255,255,0.13); color: var(--text); border-color: rgba(255,255,255,0.24); transform: translateY(-1px); }
.tab.active {
  background: linear-gradient(155deg, rgba(255,255,255,0.24), rgba(255,255,255,0.08));
  border-color: rgba(255,255,255,0.38);
  box-shadow: inset 0 1px 0 rgba(255,255,255, var(--specular-alpha)), 0 4px 14px rgba(0,0,0,0.24), 0 0 12px rgba(var(--accent-rgb), 0.22);
  color: var(--text);
}
.tab.active::after {
  content: ""; position: absolute; bottom: 2px; left: 22%; right: 22%; height: 2.5px;
  border-radius: 3px; background: var(--accent); box-shadow: 0 0 8px var(--accent);
}
.tab.pinned { min-width: 38px; max-width: 38px; flex: 0 0 38px; padding: 0; justify-content: center; }
.tab.pinned::after { content: ""; position: absolute; bottom: 3px; left: 13px; right: 13px; height: 2.5px; border-radius: 2px; background: var(--accent); opacity: 0.8; }
.tab-icon { width: 16px; height: 16px; border-radius: 4px; flex-shrink: 0; display: flex; align-items: center; justify-content: center; font-size: 11px; font-weight: 600; }
.tab-icon img { width: 16px; height: 16px; border-radius: 4px; display: block; }
.tab-spinner { width: 14px; height: 14px; border-radius: 50%; border: 2px solid rgba(255,255,255,0.22); border-top-color: var(--accent); animation: spin 0.7s linear infinite; }
@keyframes spin { to { transform: rotate(360deg); } }

.tab-title { flex: 1; overflow: hidden; text-overflow: ellipsis; white-space: nowrap; font-size: 0.9em; position: relative; z-index: 2; }
.tab.pinned .tab-title, .tab.pinned .tab-actions { display: none; }
.tab-actions { display: flex; align-items: center; gap: 2px; opacity: 0; position: relative; z-index: 2; transition: opacity calc(0.16s * var(--anim-mult)); }
.tab:hover .tab-actions, .tab.active .tab-actions { opacity: 1; }
.tab-mini-btn {
  width: 20px; height: 20px; border: none; border-radius: 50%; background: transparent; color: var(--text-dim);
  cursor: pointer; display: flex; align-items: center; justify-content: center; font-size: 11px;
  transition: transform calc(0.18s * var(--anim-mult)), background 0.15s, color 0.15s;
}
.tab-mini-btn:hover { background: rgba(255,255,255,0.22); color: #fff; transform: scale(1.12); }
.tab-mini-btn.btn-close:hover { background: rgba(255, 95, 87, 0.85); color: #fff; }
.pin-sep { width: 1px; height: 18px; background: rgba(255,255,255,0.24); margin: 0 2px; flex-shrink: 0; }
#btn-new-tab {
  width: 32px; height: 32px; border-radius: 50%; flex-shrink: 0; font-size: 18px; color: var(--text); cursor: pointer;
  display: flex; align-items: center; justify-content: center;
  transition: transform calc(0.26s * var(--anim-mult)) cubic-bezier(0.34, 1.56, 0.64, 1), background 0.2s;
}
body.compact #btn-new-tab { width: 28px; height: 28px; }
#btn-new-tab:hover { transform: scale(1.12) rotate(90deg); background: rgba(255,255,255,0.2); }

#nav-bar { height: 40px; display: flex; align-items: center; gap: 7px; }
body.compact #nav-bar { height: 34px; gap: 5px; }

.nav-btn {
  width: 34px; height: 34px; border-radius: 50%; color: var(--text); font-size: 15px; cursor: pointer;
  display: flex; align-items: center; justify-content: center; flex-shrink: 0;
  transition:
    transform calc(0.24s * var(--anim-mult)) cubic-bezier(0.34, 1.56, 0.64, 1),
    background calc(0.18s * var(--anim-mult)), box-shadow calc(0.22s * var(--anim-mult)), color 0.2s;
}
body.compact .nav-btn { width: 30px; height: 30px; font-size: 14px; }
.nav-btn:hover:not(:disabled) {
  background: rgba(255,255,255,0.22); transform: translateY(-2px) scale(1.06);
  box-shadow: inset 0 1px 0 rgba(255,255,255, var(--specular-alpha)), 0 6px 16px rgba(0,0,0,0.25);
}
.nav-btn:active:not(:disabled) { transform: scale(0.92); }
.nav-btn:disabled { opacity: 0.32; cursor: default; }

#btn-shield { width: auto; padding: 0 11px; border-radius: 17px; gap: 5px; font-size: 12px; font-weight: 600; }
#btn-shield.on { border-color: rgba(var(--accent-rgb), 0.55); color: var(--accent); }

#btn-star { width: auto; min-width: 34px; padding: 0 10px; border-radius: 17px; gap: 5px; }
#btn-star .star-count { font-size: 11.5px; font-weight: 600; opacity: 0.85; }
#btn-star.saved {
  color: #ffd659; border-color: rgba(255, 214, 89, 0.6);
  box-shadow: inset 0 1px 0 rgba(255,255,255,0.5), 0 0 14px rgba(255, 214, 89, 0.32);
}

#omnibox-wrap {
  flex: 1; height: 36px; border-radius: calc(var(--radius) * 1.1);
  display: flex; align-items: center; padding: 0 14px; gap: 9px;
  transition: all calc(0.24s * var(--anim-mult)) cubic-bezier(0.22, 1, 0.36, 1);
}
body.compact #omnibox-wrap { height: 31px; }
#omnibox-wrap:focus-within {
  border-color: var(--accent);
  box-shadow: inset 0 1px 0 rgba(255,255,255, var(--specular-alpha)), 0 0 0 3px rgba(var(--accent-rgb), 0.34), 0 8px 24px rgba(0,0,0,0.25);
  background: rgba(255,255,255,0.16);
}
#omnibox {
  flex: 1; background: transparent; border: none; outline: none;
  color: var(--text); font-size: 0.96em; font-family: inherit;
  user-select: text; position: relative; z-index: 2;
}
#omnibox::placeholder { color: var(--text-dim); }
)HTML";

static const wchar_t* HTML_PART_3 = LR"HTML(
#home-view {
  position: relative; z-index: 5;
  height: calc(100vh - var(--chrome-h));
  display: flex; flex-direction: column; align-items: center; justify-content: center;
  padding: 20px 32px 44px; gap: 22px; overflow-y: auto;
  animation: fadeSlideUp calc(0.4s * var(--anim-mult)) cubic-bezier(0.22, 1, 0.36, 1);
}
#home-view.hidden { display: none; }
@keyframes fadeSlideUp {
  from { opacity: 0; transform: translateY(14px) scale(0.985); }
  to   { opacity: 1; transform: translateY(0) scale(1); }
}

#greeting-text { font-size: 1.15em; font-weight: 500; color: var(--text-dim); letter-spacing: 0.3px; text-align: center; }
#clock-box { text-align: center; }
#clock-time {
  font-size: 4.6em; font-weight: 250; letter-spacing: -2.5px; line-height: 1.05;
  background: linear-gradient(180deg, #ffffff, rgba(255,255,255,0.72));
  -webkit-background-clip: text; background-clip: text; color: transparent;
  filter: drop-shadow(0 8px 24px rgba(0,0,0,0.32));
}
body.theme-crystal #clock-time { background: linear-gradient(180deg, #0f172a, #334155); -webkit-background-clip: text; background-clip: text; }
#clock-box.minimal #clock-time { font-size: 2.8em; font-weight: 300; }
#clock-date { font-size: 1.05em; color: var(--text-dim); margin-top: 4px; text-transform: capitalize; }

#home-search-wrap {
  width: min(650px, 92%); height: 54px; border-radius: calc(var(--radius) * 1.5);
  display: flex; align-items: center; padding: 0 10px 0 18px; gap: 12px;
  transition: all calc(0.28s * var(--anim-mult)) cubic-bezier(0.34, 1.56, 0.64, 1);
}
#home-search-wrap:focus-within {
  border-color: var(--accent);
  box-shadow: inset 0 1px 0 rgba(255,255,255, var(--specular-alpha)), 0 0 0 4px rgba(var(--accent-rgb), 0.32), 0 18px 42px rgba(0,0,0,0.34);
  transform: scale(1.02);
}
#engine-pill {
  font-size: 0.85em; font-weight: 600; padding: 6px 12px; border-radius: 14px;
  background: rgba(var(--accent-rgb), 0.18); color: var(--accent);
  border: 1px solid rgba(var(--accent-rgb), 0.35); cursor: pointer; transition: 0.2s; position: relative; z-index: 2;
}
#engine-pill:hover { background: rgba(var(--accent-rgb), 0.3); }
#home-search {
  flex: 1; background: transparent; border: none; outline: none;
  color: var(--text); font-size: 1.12em; font-family: inherit; user-select: text; position: relative; z-index: 2;
}
#home-search::placeholder { color: var(--text-dim); }
#home-search-go {
  height: 38px; padding: 0 20px; border-radius: 19px; border: none;
  background: var(--accent); color: #09101d; font-weight: 600; font-size: 0.95em;
  cursor: pointer; position: relative; z-index: 2;
  transition: transform calc(0.24s * var(--anim-mult)) cubic-bezier(0.34, 1.56, 0.64, 1), filter 0.2s;
}
#home-search-go:hover { filter: brightness(1.12); transform: scale(1.06); }
#home-search-go:active { transform: scale(0.95); }

#dial-grid {
  width: min(820px, 94%);
  display: flex;
  flex-wrap: wrap;
  justify-content: center;
  align-items: center;
  gap: 14px;
}
.dial-card {
  width: 118px; height: 102px; flex: 0 0 auto;
  border-radius: calc(var(--radius) * 1.2);
  display: flex; flex-direction: column; align-items: center; justify-content: center;
  gap: 9px; cursor: pointer; padding: 10px;
  transform-style: preserve-3d; will-change: transform; contain: layout style;
  animation: cardStagger calc(0.36s * var(--anim-mult)) cubic-bezier(0.34, 1.56, 0.64, 1) backwards;
  transition:
    transform calc(0.24s * var(--anim-mult)) cubic-bezier(0.22, 1, 0.36, 1),
    border-color calc(0.2s * var(--anim-mult)), box-shadow calc(0.24s * var(--anim-mult)), background calc(0.2s * var(--anim-mult));
}
#dial-grid.size-sm .dial-card { width: 98px; height: 86px; border-radius: calc(var(--radius) * 0.95); }
#dial-grid.size-sm .dial-icon { width: 32px; height: 32px; }
#dial-grid.size-lg .dial-card { width: 138px; height: 122px; border-radius: calc(var(--radius) * 1.35); }
#dial-grid.size-lg .dial-icon { width: 48px; height: 48px; }

@keyframes cardStagger {
  from { opacity: 0; transform: translateY(16px) scale(0.9); }
  to   { opacity: 1; transform: translateY(0) scale(1); }
}

.dial-card:hover {
  border-color: rgba(255,255,255,0.45);
  box-shadow: inset 0 1px 0 rgba(255,255,255, calc(var(--specular-alpha) + 0.15)), 0 14px 32px rgba(0,0,0,0.34), 0 0 20px rgba(var(--accent-rgb), 0.24);
}
.dial-icon {
  width: 40px; height: 40px; border-radius: 14px; background: rgba(255,255,255,0.13);
  border: 1px solid rgba(255,255,255,0.22); display: flex; align-items: center; justify-content: center;
  font-size: 18px; overflow: hidden; position: relative; z-index: 2;
  transition: transform calc(0.24s * var(--anim-mult));
}
.dial-card:hover .dial-icon { transform: scale(1.1); }
.dial-icon img { width: 24px; height: 24px; border-radius: 6px; }
.dial-name { font-size: 0.9em; max-width: 96px; overflow: hidden; text-overflow: ellipsis; white-space: nowrap; color: var(--text); position: relative; z-index: 2; }
.dial-del {
  position: absolute; top: 6px; right: 6px; width: 21px; height: 21px; z-index: 4;
  border-radius: 50%; border: none; background: rgba(0,0,0,0.52); color: #fff; font-size: 11px;
  cursor: pointer; opacity: 0; transition: opacity 0.15s, background 0.15s, transform 0.2s;
}
.dial-card:hover .dial-del { opacity: 1; }
.dial-del:hover { background: #ef4444; transform: scale(1.15); }
)HTML";

static const wchar_t* HTML_PART_4 = LR"HTML(
.modal-backdrop {
  position: fixed; inset: var(--chrome-h) 0 0 0;
  background: rgba(6, 10, 18, 0.52); backdrop-filter: blur(22px);
  display: flex; align-items: center; justify-content: center;
  z-index: 50; padding: 18px;
  opacity: 0; pointer-events: none; visibility: hidden;
  transition: opacity calc(0.22s * var(--anim-mult)) ease, visibility calc(0.22s * var(--anim-mult)) ease;
}
.modal-backdrop.fullscreen { inset: 0; z-index: 80; background: rgba(6, 10, 20, 0.62); }
.modal-backdrop.open { opacity: 1; pointer-events: auto; visibility: visible; }
.modal-card {
  border-radius: calc(var(--radius) * 1.45);
  transform: scale(0.92) translateY(16px); opacity: 0;
  transition: transform calc(0.3s * var(--anim-mult)) cubic-bezier(0.34, 1.56, 0.64, 1), opacity calc(0.22s * var(--anim-mult)) ease;
}
.modal-backdrop.open .modal-card { transform: scale(1) translateY(0); opacity: 1; }

#vault-card { width: min(820px, 94vw); height: min(630px, 84vh); display: flex; flex-direction: column; overflow: hidden; }
#vault-header { padding: 18px 22px 14px; border-bottom: 1px solid rgba(255,255,255,0.13); display: flex; align-items: center; justify-content: space-between; gap: 12px; }
.vault-title-wrap { display: flex; align-items: center; gap: 10px; }
.vault-star-badge {
  width: 36px; height: 36px; border-radius: 12px; font-size: 18px;
  display: flex; align-items: center; justify-content: center;
  background: rgba(255, 214, 89, 0.18); border: 1px solid rgba(255, 214, 89, 0.45); color: #ffd659;
}
#vault-toolbar { padding: 12px 22px; border-bottom: 1px solid rgba(255,255,255,0.10); display: flex; flex-wrap: wrap; align-items: center; gap: 8px; background: rgba(0,0,0,0.14); }
.vault-chip {
  padding: 6px 13px; border-radius: 14px; border: 1px solid rgba(255,255,255,0.16);
  background: rgba(255,255,255,0.06); color: var(--text-dim); cursor: pointer; font-size: 0.88em; font-weight: 500; transition: 0.2s;
}
.vault-chip:hover { background: rgba(255,255,255,0.14); color: var(--text); }
.vault-chip.active { background: rgba(var(--accent-rgb), 0.26); border-color: rgba(var(--accent-rgb), 0.55); color: var(--text); }
#vault-search { margin-left: auto; width: 210px; padding: 6px 12px; }

#vault-list { flex: 1; overflow-y: auto; padding: 16px 22px 22px; display: flex; flex-direction: column; gap: 10px; scrollbar-width: thin; scrollbar-color: rgba(255,255,255,0.22) transparent; }
.vault-item {
  display: flex; align-items: center; gap: 12px; padding: 11px 14px; border-radius: 16px;
  background: rgba(255,255,255,0.06); border: 1px solid rgba(255,255,255,0.11);
  transition: all calc(0.2s * var(--anim-mult));
}
.vault-item:hover { background: rgba(255,255,255,0.12); border-color: rgba(255,255,255,0.26); transform: translateX(3px); }
.vault-ico { width: 34px; height: 34px; border-radius: 10px; flex-shrink: 0; background: rgba(255,255,255,0.10); border: 1px solid rgba(255,255,255,0.16); display: flex; align-items: center; justify-content: center; overflow: hidden; font-size: 15px; }
.vault-ico img { width: 20px; height: 20px; border-radius: 4px; }
.vault-info { flex: 1; min-width: 0; cursor: pointer; }
.vault-name { font-size: 0.96em; font-weight: 600; white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
.vault-meta { font-size: 0.8em; color: var(--text-dim); white-space: nowrap; overflow: hidden; text-overflow: ellipsis; margin-top: 2px; }
.vault-tag { font-size: 0.75em; padding: 3px 9px; border-radius: 10px; background: rgba(var(--accent-rgb), 0.18); color: var(--accent); border: 1px solid rgba(var(--accent-rgb), 0.32); flex-shrink: 0; }
.vault-empty { margin: auto; text-align: center; color: var(--text-dim); padding: 36px 20px; display: flex; flex-direction: column; align-items: center; gap: 10px; }
#vault-quick-add { padding: 12px 22px; border-top: 1px solid rgba(255,255,255,0.12); background: rgba(0,0,0,0.16); display: flex; gap: 8px; align-items: center; flex-wrap: wrap; }

#setup-card { width: min(740px, 94vw); max-height: 88vh; display: flex; flex-direction: column; overflow: hidden; }
#setup-progress { height: 4px; background: rgba(255,255,255,0.10); width: 100%; }
#setup-progress-fill { height: 100%; width: 20%; background: linear-gradient(90deg, var(--accent), #fff); box-shadow: 0 0 14px var(--accent); transition: width calc(0.4s * var(--anim-mult)) cubic-bezier(0.22, 1, 0.36, 1); }
#setup-body { padding: 28px 34px 20px; flex: 1; overflow-y: auto; }
.setup-step { display: none; flex-direction: column; gap: 16px; }
.setup-step.active { display: flex; animation: paneIn calc(0.3s * var(--anim-mult)) cubic-bezier(0.22, 1, 0.36, 1); }
.setup-hero { text-align: center; padding: 10px 0 4px; display: flex; flex-direction: column; align-items: center; gap: 10px; }
.setup-logo {
  width: 68px; height: 68px; border-radius: 22px; font-size: 32px;
  display: flex; align-items: center; justify-content: center;
  background: linear-gradient(145deg, rgba(var(--accent-rgb), 0.42), rgba(255,255,255,0.12));
  border: 1px solid rgba(255,255,255,0.42);
  box-shadow: 0 12px 32px rgba(var(--accent-rgb), 0.32), inset 0 1px 0 rgba(255,255,255,0.65);
}
.setup-h1 { font-size: 1.75em; font-weight: 700; letter-spacing: -0.4px; }
.setup-sub { font-size: 0.98em; color: var(--text-dim); max-width: 520px; line-height: 1.45; }

.preset-grid { display: grid; grid-template-columns: repeat(auto-fill, minmax(125px, 1fr)); gap: 10px; }
.preset-tile {
  padding: 12px 10px; border-radius: 16px; cursor: pointer; text-align: center;
  background: rgba(255,255,255,0.06); border: 1px solid rgba(255,255,255,0.14);
  transition: all calc(0.2s * var(--anim-mult)); display: flex; flex-direction: column; align-items: center; gap: 7px; font-size: 0.9em;
}
.preset-tile:hover { background: rgba(255,255,255,0.14); transform: translateY(-2px); }
.preset-tile.active { border-color: var(--accent); background: rgba(var(--accent-rgb), 0.22); box-shadow: 0 0 0 2px rgba(var(--accent-rgb), 0.3); }
.preset-dot { width: 28px; height: 28px; border-radius: 50%; border: 2px solid rgba(255,255,255,0.5); }

#setup-footer { padding: 16px 34px 22px; border-top: 1px solid rgba(255,255,255,0.12); display: flex; align-items: center; justify-content: space-between; background: rgba(0,0,0,0.14); }
#setup-dots { display: flex; gap: 7px; }
.s-dot { width: 8px; height: 8px; border-radius: 50%; background: rgba(255,255,255,0.22); transition: 0.25s; }
.s-dot.active { width: 24px; border-radius: 6px; background: var(--accent); }
)HTML";

static const wchar_t* HTML_PART_5 = LR"HTML(
#settings-card { width: min(880px, 95vw); height: min(650px, 85vh); display: grid; grid-template-columns: 225px 1fr; overflow: hidden; }
#settings-nav { padding: 20px 14px; border-right: 1px solid rgba(255,255,255,0.14); background: rgba(0,0,0,0.16); display: flex; flex-direction: column; gap: 6px; }
.settings-brand { padding: 4px 10px 14px; font-size: 1.15em; font-weight: 700; display: flex; align-items: center; gap: 8px; }
.settings-brand span { color: var(--accent); }
.s-tab-btn {
  display: flex; align-items: center; gap: 10px; padding: 11px 13px; border-radius: 14px;
  border: 1px solid transparent; background: transparent; color: var(--text-dim); cursor: pointer;
  font-size: 0.96em; font-weight: 500; text-align: left; transition: all calc(0.2s * var(--anim-mult));
}
.s-tab-btn:hover { background: rgba(255,255,255,0.09); color: var(--text); transform: translateX(3px); }
.s-tab-btn.active {
  background: linear-gradient(135deg, rgba(var(--accent-rgb), 0.26), rgba(255,255,255,0.08));
  border-color: rgba(var(--accent-rgb), 0.45); color: var(--text); box-shadow: inset 0 1px 0 rgba(255,255,255,0.3);
}
#settings-body { display: flex; flex-direction: column; overflow: hidden; }
#settings-top { padding: 18px 24px 14px; border-bottom: 1px solid rgba(255,255,255,0.12); display: flex; align-items: center; justify-content: space-between; }
#settings-title { font-size: 1.3em; font-weight: 600; }
#settings-scroll { flex: 1; overflow-y: auto; padding: 18px 24px 26px; scrollbar-width: thin; scrollbar-color: rgba(255,255,255,0.22) transparent; }

.s-pane { display: none; flex-direction: column; gap: 12px; }
.s-pane.active { display: flex; animation: paneIn calc(0.26s * var(--anim-mult)) cubic-bezier(0.22, 1, 0.36, 1); }
@keyframes paneIn { from { opacity: 0; transform: translateX(14px); } to { opacity: 1; transform: translateX(0); } }

.s-group-title { font-size: 0.8em; font-weight: 700; text-transform: uppercase; letter-spacing: 1px; color: var(--accent); margin: 8px 4px 2px; }
.setting-row {
  display: flex; align-items: center; justify-content: space-between; gap: 16px;
  padding: 12px 15px; border-radius: 16px;
  background: rgba(255,255,255,0.06); border: 1px solid rgba(255,255,255,0.11);
  transition: background 0.18s, border-color 0.18s;
}
.setting-row:hover { background: rgba(255,255,255,0.10); border-color: rgba(255,255,255,0.20); }
.setting-label { font-size: 0.98em; font-weight: 500; }
.setting-sub { font-size: 0.82em; color: var(--text-dim); margin-top: 2px; }
.val-badge { display: inline-block; min-width: 44px; text-align: right; font-size: 0.88em; font-weight: 600; color: var(--accent); margin-right: 6px; }

.switch { position: relative; width: 46px; height: 26px; flex-shrink: 0; }
.switch input { opacity: 0; width: 0; height: 0; }
.slider {
  position: absolute; inset: 0; border-radius: 26px; cursor: pointer;
  background: rgba(255,255,255,0.16); border: 1px solid rgba(255,255,255,0.22);
  transition: all calc(0.24s * var(--anim-mult));
}
.slider::before {
  content: ""; position: absolute; width: 20px; height: 20px; left: 2px; top: 2px;
  border-radius: 50%; background: #fff; box-shadow: 0 2px 6px rgba(0,0,0,0.3);
  transition: transform calc(0.26s * var(--anim-mult)) cubic-bezier(0.34, 1.56, 0.64, 1);
}
.switch input:checked + .slider { background: var(--accent); border-color: transparent; box-shadow: 0 0 14px rgba(var(--accent-rgb), 0.55); }
.switch input:checked + .slider::before { transform: translateX(20px); }

select, input.glass-input {
  background: rgba(12, 18, 30, 0.74); color: #f3f7ff;
  border: 1px solid rgba(255,255,255,0.22); border-radius: 12px;
  padding: 8px 12px; font-size: 0.92em; font-family: inherit; outline: none; user-select: text;
}
select:focus, input.glass-input:focus { border-color: var(--accent); box-shadow: 0 0 0 3px rgba(var(--accent-rgb), 0.25); }
input[type="range"] { accent-color: var(--accent); cursor: pointer; width: 135px; }
input[type="color"] { width: 44px; height: 32px; border: 1px solid rgba(255,255,255,0.3); border-radius: 10px; background: transparent; cursor: pointer; padding: 2px; }

.pill-btn {
  padding: 8px 15px; border-radius: 14px; border: 1px solid rgba(255,255,255,0.22);
  background: rgba(255,255,255,0.12); color: var(--text); cursor: pointer;
  font-size: 0.9em; font-weight: 500; white-space: nowrap;
  transition: transform calc(0.2s * var(--anim-mult)) cubic-bezier(0.34, 1.56, 0.64, 1), background 0.18s;
}
.pill-btn:hover { background: rgba(255,255,255,0.22); transform: translateY(-1px); }
.pill-btn:active { transform: scale(0.95); }
.pill-btn.primary { background: var(--accent); color: #08101c; border-color: transparent; font-weight: 600; }
.pill-btn.gold { background: rgba(255, 214, 89, 0.22); border-color: rgba(255, 214, 89, 0.52); color: #ffe58f; }
.pill-btn.danger { background: rgba(239, 68, 68, 0.22); border-color: rgba(239, 68, 68, 0.45); color: #fecaca; }
.pill-btn.danger:hover { background: rgba(239, 68, 68, 0.4); }

#toast-stack { position: fixed; bottom: 22px; left: 50%; transform: translateX(-50%); z-index: 99; display: flex; flex-direction: column; gap: 8px; pointer-events: none; }
.toast { padding: 10px 20px; border-radius: 22px; font-size: 0.92em; font-weight: 500; animation: toastIn calc(0.3s * var(--anim-mult)) cubic-bezier(0.34, 1.56, 0.64, 1); }
@keyframes toastIn { from { opacity: 0; transform: translateY(18px) scale(0.88); } to { opacity: 1; transform: translateY(0) scale(1); } }
</style>
</head>
<body>
  <div id="top-resize-handle"></div>
  <div id="wallpaper-layer"></div>
  <div id="liquid-bg">
    <div class="orb orb-1"></div>
    <div class="orb orb-2"></div>
    <div class="orb orb-3"></div>
  </div>

  <div id="chrome">
    <div id="top-row">
      <div id="mac-controls">
        <button id="mac-close" class="mac-btn mac-close" title="Закрыть">
          <svg viewBox="0 0 10 10" fill="none" stroke="currentColor"><path d="M2.2 2.2L7.8 7.8M7.8 2.2L2.2 7.8"/></svg>
        </button>
        <button id="mac-min" class="mac-btn mac-min" title="Свернуть">
          <svg viewBox="0 0 10 10" fill="none" stroke="currentColor"><path d="M2 5H8"/></svg>
        </button>
        <button id="mac-max" class="mac-btn mac-max" title="На весь экран / Восстановить">
          <svg viewBox="0 0 10 10" fill="none" stroke="currentColor"><path d="M2.4 7.6L7.6 2.4M4.5 2.4H7.6V5.5M5.5 7.6H2.4V4.5"/></svg>
        </button>
      </div>
      <div id="tab-strip"></div>
    </div>

    <div id="nav-bar">
      <button id="btn-back" class="nav-btn glass glare" title="Назад">←</button>
      <button id="btn-fwd" class="nav-btn glass glare" title="Вперёд">→</button>
      <button id="btn-reload" class="nav-btn glass glare" title="Обновить / Остановить">↻</button>
      <button id="btn-home" class="nav-btn glass glare" title="Начальная страница">⌂</button>
      <div id="omnibox-wrap" class="glass glare">
        <span id="site-badge">✦</span>
        <input id="omnibox" type="text" placeholder="Введите адрес сайта или поисковый запрос..." autocomplete="off">
      </div>
      <button id="btn-shield" class="nav-btn glass glare on" title="Блокировщик рекламы">🛡 <span id="shield-num">0</span></button>
      <button id="btn-star" class="nav-btn glass glare" title="Хранилище вкладок (Ctrl+D)">★ <span id="star-count" class="star-count">0</span></button>
      <button id="btn-settings" class="nav-btn glass glare" title="Настройки (Ctrl+,)">⚙</button>
    </div>
    <div id="load-bar"></div>
  </div>

  <main id="home-view">
    <div id="greeting-text"></div>
    <div id="clock-box">
      <div id="clock-time">00:00</div>
      <div id="clock-date"></div>
    </div>
    <div id="home-search-wrap" class="glass glare">
      <span id="engine-pill" title="Нажми, чтобы сменить поисковик">Google</span>
      <input id="home-search" type="text" placeholder="Искать в интернете или ввести URL..." autocomplete="off">
      <button id="home-search-go">Найти</button>
    </div>
    <div id="dial-grid"></div>
  </main>
)HTML";

static const wchar_t* HTML_PART_6 = LR"HTML(
  <div id="vault-modal" class="modal-backdrop">
    <div id="vault-card" class="modal-card glass">
      <div id="vault-header">
        <div class="vault-title-wrap">
          <div class="vault-star-badge">★</div>
          <div>
            <div style="font-size:1.18em;font-weight:700">Хранилище вкладок</div>
            <div style="font-size:0.82em;color:var(--text-dim)">Отдельный сейф для отложенных вкладок и сессий</div>
          </div>
        </div>
        <div style="display:flex;gap:8px;align-items:center">
          <button id="btn-save-cur-tab" class="pill-btn gold">★ Сохранить текущую</button>
          <button id="btn-save-all-tabs" class="pill-btn primary">📦 Сохранить все вкладки</button>
          <button id="btn-close-vault" class="nav-btn glass">✕</button>
        </div>
      </div>

      <div id="vault-toolbar">
        <button class="vault-chip active" data-cat="all">Все</button>
        <button class="vault-chip" data-cat="saved">★ Избранное</button>
        <button class="vault-chip" data-cat="work">💼 Работа</button>
        <button class="vault-chip" data-cat="media">🎬 Медиа</button>
        <button class="vault-chip" data-cat="ideas">💡 Идеи</button>
        <button class="vault-chip" data-cat="sessions">📦 Сессии</button>
        <input id="vault-search" class="glass-input" placeholder="Поиск в хранилище...">
      </div>

      <div id="vault-list"></div>

      <div id="vault-quick-add">
        <input id="vq-title" class="glass-input" style="flex:1;min-width:140px" placeholder="Название вкладки...">
        <input id="vq-url" class="glass-input" style="flex:1.4;min-width:180px" placeholder="https://example.com">
        <select id="vq-cat">
          <option value="saved">★ Избранное</option>
          <option value="work">💼 Работа</option>
          <option value="media">🎬 Медиа</option>
          <option value="ideas">💡 Идеи</option>
        </select>
        <button id="btn-vq-add" class="pill-btn primary">+ В хранилище</button>
      </div>
    </div>
  </div>

  <div id="setup-modal" class="modal-backdrop fullscreen">
    <div id="setup-card" class="modal-card glass">
      <div id="setup-progress"><div id="setup-progress-fill"></div></div>
      <div id="setup-body">
        <div class="setup-step active" data-step="1">
          <div class="setup-hero">
            <div class="setup-logo">✦</div>
            <div class="setup-h1">Добро пожаловать в GitiNext</div>
            <div class="setup-sub">Настрой браузер под себя за 30 секунд. Все изменения применяются вживую.</div>
          </div>
          <div class="setting-row">
            <div><div class="setting-label">Как к тебе обращаться?</div><div class="setting-sub">Отображается в приветствии на старте</div></div>
            <input id="w-username" class="glass-input" style="width:220px" placeholder="Твоё имя">
          </div>
          <div class="setting-row">
            <div><div class="setting-label">Поисковая система</div><div class="setting-sub">Для адресной строки и главного экрана</div></div>
            <select id="w-engine">
              <option value="google">Google</option>
              <option value="yandex">Яндекс</option>
              <option value="duckduckgo">DuckDuckGo</option>
              <option value="bing">Bing</option>
              <option value="brave">Brave Search</option>
            </select>
          </div>
        </div>

        <div class="setup-step" data-step="2">
          <div class="setup-h1">Выбери стиль Liquid Glass</div>
          <div class="setup-sub">Кликай по темам — стекло меняется в реальном времени.</div>
          <div class="preset-grid" id="w-theme-grid">
            <div class="preset-tile active" data-theme="ice"><div class="preset-dot" style="background:linear-gradient(135deg,#388bfd,#a855f7)"></div>Ледяное стекло</div>
            <div class="preset-tile" data-theme="aurora"><div class="preset-dot" style="background:linear-gradient(135deg,#2dd4bf,#6366f1)"></div>Аврора</div>
            <div class="preset-tile" data-theme="sunset"><div class="preset-dot" style="background:linear-gradient(135deg,#f472b6,#fb923c)"></div>Закат</div>
            <div class="preset-tile" data-theme="cyber"><div class="preset-dot" style="background:linear-gradient(135deg,#ec4899,#06b6d4)"></div>Киберпанк</div>
            <div class="preset-tile" data-theme="emerald"><div class="preset-dot" style="background:linear-gradient(135deg,#10b981,#14b8a6)"></div>Изумруд</div>
            <div class="preset-tile" data-theme="obsidian"><div class="preset-dot" style="background:linear-gradient(135deg,#475569,#0f172a)"></div>Обсидиан</div>
            <div class="preset-tile" data-theme="crystal"><div class="preset-dot" style="background:linear-gradient(135deg,#e0f2fe,#fbcfe8)"></div>Светлый</div>
          </div>
          <div class="setting-row">
            <div><div class="setting-label">Материал окна Windows 11</div><div class="setting-sub">Системная прозрачность</div></div>
            <select id="w-backdrop">
              <option value="3">Acrylic (Liquid Glass)</option>
              <option value="2">Mica</option>
              <option value="4">Mica Alt</option>
              <option value="1">Без прозрачности</option>
            </select>
          </div>
          <div class="setting-row">
            <div><div class="setting-label">Акцентный цвет и размытие</div><div class="setting-sub">Подсветка и матовость</div></div>
            <div style="display:flex;align-items:center;gap:12px">
              <input id="w-accent" type="color" value="#66b8ff">
              <input id="w-blur" type="range" min="4" max="46" value="26">
            </div>
          </div>
        </div>

        <div class="setup-step" data-step="3">
          <div class="setup-h1">Анимации и Стартовый экран</div>
          <div class="setup-sub">Выбери баланс плавности и производительности.</div>
          <div class="setting-row">
            <div><div class="setting-label">Уровень анимаций</div><div class="setting-sub">Сферы, 3D-наклон, блики и волны</div></div>
            <select id="w-anim-preset">
              <option value="full">Максимум (жидкая физика + сферы + 3D)</option>
              <option value="balanced">Сбалансированный (плавно, меньше GPU)</option>
              <option value="off">Минимализм (без анимаций)</option>
            </select>
          </div>
          <div class="setting-row">
            <div><div class="setting-label">Стиль часов на старте</div><div class="setting-sub">Отображение времени</div></div>
            <select id="w-clock">
              <option value="large">Крупные (Liquid)</option>
              <option value="minimal">Компактные</option>
              <option value="off">Не показывать</option>
            </select>
          </div>
          <div class="setting-row">
            <div><div class="setting-label">Компактная верхняя панель</div><div class="setting-sub">Больше места для сайтов</div></div>
            <label class="switch"><input id="w-compact" type="checkbox"><span class="slider"></span></label>
          </div>
        </div>

        <div class="setup-step" data-step="4">
          <div class="setup-h1">Защита и Оптимизация</div>
          <div class="setup-sub">Фильтрация рекламы и экономия памяти.</div>
          <div class="setting-row">
            <div><div class="setting-label">Встроенный блокировщик рекламы</div><div class="setting-sub">Режет баннеры и трекеры на уровне C++</div></div>
            <label class="switch"><input id="w-adblock" type="checkbox" checked><span class="slider"></span></label>
          </div>
          <div class="setting-row">
            <div><div class="setting-label">Принудительная тёмная тема сайтов</div><div class="setting-sub">Перекрашивает белые сайты в тёмный</div></div>
            <label class="switch"><input id="w-darkweb" type="checkbox"><span class="slider"></span></label>
          </div>
          <div class="setting-row">
            <div><div class="setting-label">Усыплять фоновые вкладки (Экономия ОЗУ)</div><div class="setting-sub">Замораживает неактивные вкладки в памяти</div></div>
            <label class="switch"><input id="w-sleep" type="checkbox"><span class="slider"></span></label>
          </div>
          <div class="setting-row">
            <div><div class="setting-label">Восстанавливать закреплённые вкладки</div><div class="setting-sub">Открывать Pinned-вкладки при запуске</div></div>
            <label class="switch"><input id="w-restore-pin" type="checkbox" checked><span class="slider"></span></label>
          </div>
        </div>

        <div class="setup-step" data-step="5">
          <div class="setup-hero">
            <div class="setup-logo">✓</div>
            <div class="setup-h1">Всё готово к запуску!</div>
            <div class="setup-sub" id="w-summary"></div>
          </div>
          <div class="setting-row">
            <div><div class="setting-label">Хранилище вкладок ★</div><div class="setting-sub">Нажми ★ в панели, чтобы откладывать вкладки и целые сессии.</div></div>
          </div>
          <div class="setting-row">
            <div><div class="setting-label">Управление окном как на Mac</div><div class="setting-sub">Светофор слева сверху, перетаскивание за пустую область панели вкладок.</div></div>
          </div>
        </div>
      </div>
      <div id="setup-footer">
        <button id="btn-setup-skip" class="pill-btn">Пропустить</button>
        <div id="setup-dots"><div class="s-dot active"></div><div class="s-dot"></div><div class="s-dot"></div><div class="s-dot"></div><div class="s-dot"></div></div>
        <div style="display:flex;gap:8px">
          <button id="btn-setup-prev" class="pill-btn" style="display:none">Назад</button>
          <button id="btn-setup-next" class="pill-btn primary">Далее →</button>
        </div>
      </div>
    </div>
  </div>
)HTML";

static const wchar_t* HTML_PART_7 = LR"HTML(
  <div id="settings-modal" class="modal-backdrop">
    <div id="settings-card" class="modal-card glass">
      <aside id="settings-nav">
        <div class="settings-brand">✦ Giti<span>Next</span></div>
        <button class="s-tab-btn active" data-pane="pane-glass">💎 Стекло и Вид</button>
        <button class="s-tab-btn" data-pane="pane-anim">✨ Анимации и Физика</button>
        <button class="s-tab-btn" data-pane="pane-home">🏠 Стартовая страница</button>
        <button class="s-tab-btn" data-pane="pane-engine">🚀 Браузер и Движок</button>
        <button class="s-tab-btn" data-pane="pane-privacy">🛡 Приватность и Данные</button>
        <div style="margin-top:auto;padding:8px 10px;font-size:0.78em;color:var(--text-dim)">
          Ctrl+T новая • Ctrl+W закрыть<br>Ctrl+D хранилище ★<br>Ctrl+L адрес • Ctrl+, опции
        </div>
      </aside>

      <section id="settings-body">
        <div id="settings-top">
          <div id="settings-title">Стекло и Внешний вид</div>
          <button id="btn-close-settings" class="nav-btn glass">✕</button>
        </div>
        <div id="settings-scroll">

          <div id="pane-glass" class="s-pane active">
            <div class="s-group-title">Окно Windows 11</div>
            <div class="setting-row">
              <div><div class="setting-label">Системное стекло (Backdrop)</div><div class="setting-sub">Прозрачность окна поверх рабочего стола</div></div>
              <select id="s-backdrop">
                <option value="3">Acrylic (Liquid Glass)</option>
                <option value="2">Mica</option>
                <option value="4">Mica Alt</option>
                <option value="1">Без прозрачности</option>
              </select>
            </div>
            <div class="setting-row">
              <div><div class="setting-label">Углы окна Windows</div><div class="setting-sub">Скругление рамки приложения</div></div>
              <select id="s-corners">
                <option value="2">Скруглённые (по умолчанию)</option>
                <option value="3">Мягкое скругление</option>
                <option value="1">Острые углы</option>
              </select>
            </div>
            <div class="s-group-title">Тема и Цвета</div>
            <div class="setting-row">
              <div><div class="setting-label">Цветовой пресет</div><div class="setting-sub">Атмосфера стекла и живых сфер</div></div>
              <select id="s-theme">
                <option value="ice">Ледяное стекло</option>
                <option value="aurora">Аврора</option>
                <option value="sunset">Неоновый закат</option>
                <option value="cyber">Киберпанк</option>
                <option value="emerald">Изумруд</option>
                <option value="obsidian">Обсидиан</option>
                <option value="crystal">Светлый кристалл</option>
              </select>
            </div>
            <div class="setting-row">
              <div><div class="setting-label">Акцентный цвет и рамка окна</div><div class="setting-sub">Подсветка кнопок, полосы загрузки и границ</div></div>
              <input id="s-accent" type="color" value="#66b8ff">
            </div>
            <div class="s-group-title">Тонкая настройка Liquid Glass</div>
            <div class="setting-row">
              <div><div class="setting-label">Сила размытия (Blur)</div><div class="setting-sub">Матовость стеклянных элементов</div></div>
              <div><span id="v-blur" class="val-badge">26px</span><input id="s-blur" type="range" min="0" max="50" value="26"></div>
            </div>
            <div class="setting-row">
              <div><div class="setting-label">Плотность стекла</div><div class="setting-sub">Видимость стеклянных поверхностей</div></div>
              <div><span id="v-alpha" class="val-badge">11%</span><input id="s-alpha" type="range" min="3" max="32" value="11"></div>
            </div>
            <div class="setting-row">
              <div><div class="setting-label">Затемнение фона окна</div><div class="setting-sub">Контрастность подложки</div></div>
              <div><span id="v-tint" class="val-badge">46%</span><input id="s-tint" type="range" min="10" max="92" value="46"></div>
            </div>
            <div class="setting-row">
              <div><div class="setting-label">Насыщенность стекла</div><div class="setting-sub">Яркость цветов сквозь стекло</div></div>
              <div><span id="v-sat" class="val-badge">190%</span><input id="s-sat" type="range" min="100" max="280" value="190"></div>
            </div>
            <div class="setting-row">
              <div><div class="setting-label">Яркость бликов граней</div><div class="setting-sub">Стеклянная кромка и рефлекс</div></div>
              <div><span id="v-spec" class="val-badge">44%</span><input id="s-spec" type="range" min="0" max="90" value="44"></div>
            </div>
            <div class="setting-row">
              <div><div class="setting-label">Скругление интерфейса</div><div class="setting-sub">Радиус вкладок и карточек</div></div>
              <div><span id="v-radius" class="val-badge">18px</span><input id="s-radius" type="range" min="6" max="28" value="18"></div>
            </div>
            <div class="setting-row">
              <div><div class="setting-label">Размер шрифта интерфейса</div><div class="setting-sub">Масштаб текста меню и вкладок</div></div>
              <div><span id="v-uiscale" class="val-badge">100%</span><input id="s-uiscale" type="range" min="85" max="125" value="100"></div>
            </div>
            <div class="setting-row">
              <div><div class="setting-label">Компактная верхняя панель</div><div class="setting-sub">Уменьшает высоту шапки</div></div>
              <label class="switch"><input id="s-compact" type="checkbox"><span class="slider"></span></label>
            </div>
          </div>

          <div id="pane-anim" class="s-pane">
            <div class="s-group-title">Общая физика</div>
            <div class="setting-row">
              <div><div class="setting-label">Включить все анимации</div><div class="setting-sub">Пружинные переходы и схлопывание вкладок</div></div>
              <label class="switch"><input id="s-anim" type="checkbox" checked><span class="slider"></span></label>
            </div>
            <div class="setting-row">
              <div><div class="setting-label">Скорость анимаций</div><div class="setting-sub">Множитель длительности эффектов</div></div>
              <select id="s-anim-speed">
                <option value="1.55">Кинематографично (медленно)</option>
                <option value="1">Стандарт (упруго)</option>
                <option value="0.58">Быстро и резко</option>
                <option value="0.22">Турбо</option>
              </select>
            </div>
            <div class="s-group-title">Интерактивные эффекты</div>
            <div class="setting-row">
              <div><div class="setting-label">Живые переливающиеся сферы</div><div class="setting-sub">Автоматически отключаются при открытии сайтов</div></div>
              <label class="switch"><input id="s-orbs" type="checkbox" checked><span class="slider"></span></label>
            </div>
            <div class="setting-row">
              <div><div class="setting-label">Стеклянный блик за курсором</div><div class="setting-sub">Световое пятно следует за мышью</div></div>
              <label class="switch"><input id="s-glare" type="checkbox" checked><span class="slider"></span></label>
            </div>
            <div class="setting-row">
              <div><div class="setting-label">3D-наклон плиток быстрого доступа</div><div class="setting-sub">Объёмный наклон карточек при наведении</div></div>
              <label class="switch"><input id="s-tilt" type="checkbox" checked><span class="slider"></span></label>
            </div>
            <div class="setting-row">
              <div><div class="setting-label">Жидкая волна при клике (Ripple)</div><div class="setting-sub">Световой импульс при нажатии</div></div>
              <label class="switch"><input id="s-ripple" type="checkbox" checked><span class="slider"></span></label>
            </div>
            <div class="setting-row">
              <div><div class="setting-label">Неоновая полоса загрузки</div><div class="setting-sub">Прогресс-бар под панелью</div></div>
              <label class="switch"><input id="s-loadbar" type="checkbox" checked><span class="slider"></span></label>
            </div>
          </div>

          <div id="pane-home" class="s-pane">
            <div class="s-group-title">Поиск и Приветствие</div>
            <div class="setting-row">
              <div><div class="setting-label">Поисковая система</div><div class="setting-sub">Для адресной строки и стартового экрана</div></div>
              <select id="s-engine">
                <option value="google">Google</option>
                <option value="yandex">Яндекс</option>
                <option value="duckduckgo">DuckDuckGo</option>
                <option value="bing">Bing</option>
                <option value="brave">Brave Search</option>
                <option value="youtube">YouTube</option>
                <option value="wiki">Википедия</option>
              </select>
            </div>
            <div class="setting-row">
              <div><div class="setting-label">Показывать приветствие</div><div class="setting-sub">Зависит от времени суток</div></div>
              <label class="switch"><input id="s-show-greet" type="checkbox" checked><span class="slider"></span></label>
            </div>
            <div class="setting-row">
              <div><div class="setting-label">Имя в приветствии</div><div class="setting-sub">Например: «Добрый вечер, ...»</div></div>
              <input id="s-username" class="glass-input" style="width:180px" placeholder="Твоё имя">
            </div>
            <div class="s-group-title">Часы и Сетка</div>
            <div class="setting-row">
              <div><div class="setting-label">Стиль часов</div><div class="setting-sub">Вид времени на старте</div></div>
              <select id="s-clock-style">
                <option value="large">Крупные (Liquid)</option>
                <option value="minimal">Компактные</option>
                <option value="off">Скрыть часы</option>
              </select>
            </div>
            <div class="setting-row">
              <div><div class="setting-label">Показывать секунды</div><div class="setting-sub">Формат ЧЧ:ММ:СС</div></div>
              <label class="switch"><input id="s-clock-sec" type="checkbox"><span class="slider"></span></label>
            </div>
            <div class="setting-row">
              <div><div class="setting-label">Показывать дату</div><div class="setting-sub">День недели и число</div></div>
              <label class="switch"><input id="s-clock-date" type="checkbox" checked><span class="slider"></span></label>
            </div>
            <div class="setting-row">
              <div><div class="setting-label">Макс. плиток в ряду</div><div class="setting-sub">Всегда выравниваются по центру</div></div>
              <select id="s-dial-cols">
                <option value="auto">Авто</option>
                <option value="4">4 в ряд</option>
                <option value="5">5 в ряд</option>
                <option value="6">6 в ряд</option>
                <option value="8">8 в ряд</option>
              </select>
            </div>
            <div class="setting-row">
              <div><div class="setting-label">Размер плиток</div><div class="setting-sub">Крупность иконок</div></div>
              <select id="s-dial-size">
                <option value="sm">Компактные</option>
                <option value="md">Средние</option>
                <option value="lg">Крупные</option>
              </select>
            </div>
            <div class="s-group-title">Свой фон стартовой страницы</div>
            <div class="setting-row">
              <div><div class="setting-label">URL фоновой картинки</div><div class="setting-sub">Оставь пустым для системного стекла</div></div>
              <input id="s-wallpaper" class="glass-input" style="width:220px" placeholder="https://.../bg.jpg">
            </div>
            <div class="setting-row">
              <div><div class="setting-label">Прозрачность обоев</div><div class="setting-sub">Насколько видна картинка</div></div>
              <div><span id="v-wpop" class="val-badge">45%</span><input id="s-wpop" type="range" min="10" max="100" value="45"></div>
            </div>
            <div style="display:flex;justify-content:flex-end;margin-top:4px">
              <button id="btn-reset-dials" class="pill-btn">Сбросить плитки по умолчанию</button>
            </div>
          </div>

          <div id="pane-engine" class="s-pane">
            <div class="s-group-title">Отображение и Производительность</div>
            <div class="setting-row">
              <div><div class="setting-label">Масштаб страниц по умолчанию</div><div class="setting-sub">Применяется ко всем вкладкам</div></div>
              <div><span id="v-zoom" class="val-badge">100%</span><input id="s-zoom" type="range" min="50" max="200" step="5" value="100"></div>
            </div>
            <div class="setting-row">
              <div><div class="setting-label">Усыплять фоновые вкладки (Экономия ОЗУ)</div><div class="setting-sub">Замораживает скрытые вкладки через WebView2 TrySuspend</div></div>
              <label class="switch"><input id="s-sleep" type="checkbox"><span class="slider"></span></label>
            </div>
            <div class="setting-row">
              <div><div class="setting-label">Принудительная тёмная тема сайтов</div><div class="setting-sub">Chromium Auto Dark Mode</div></div>
              <label class="switch"><input id="s-force-dark" type="checkbox"><span class="slider"></span></label>
            </div>
            <div class="setting-row">
              <div><div class="setting-label">Поверх всех окон (Always on Top)</div><div class="setting-sub">Закрепить поверх других программ</div></div>
              <label class="switch"><input id="s-topmost" type="checkbox"><span class="slider"></span></label>
            </div>
            <div class="s-group-title">Вкладки и Первоначальная настройка</div>
            <div class="setting-row">
              <div><div class="setting-label">Сохранять закреплённые вкладки</div><div class="setting-sub">Открывать Pinned-вкладки при запуске</div></div>
              <label class="switch"><input id="s-restore-pin" type="checkbox" checked><span class="slider"></span></label>
            </div>
            <div class="setting-row">
              <div><div class="setting-label">Подмена User-Agent</div><div class="setting-sub">Притворяться другим устройством</div></div>
              <select id="s-ua">
                <option value="desktop">Windows Desktop (Стандарт)</option>
                <option value="macos">macOS Safari</option>
                <option value="iphone">iPhone (Мобильные сайты)</option>
                <option value="android">Android Chrome</option>
              </select>
            </div>
            <div class="setting-row">
              <div><div class="setting-label">Мастер первоначальной настройки</div><div class="setting-sub">Запустить экран настройки заново</div></div>
              <button id="btn-rerun-setup" class="pill-btn primary">Запустить мастер</button>
            </div>
          </div>

          <div id="pane-privacy" class="s-pane">
            <div class="s-group-title">Защита</div>
            <div class="setting-row">
              <div><div class="setting-label">Встроенный блокировщик рекламы</div><div class="setting-sub">Режет рекламу и трекеры в C++ движке</div></div>
              <label class="switch"><input id="s-adblock" type="checkbox" checked><span class="slider"></span></label>
            </div>
            <div class="setting-row">
              <div><div class="setting-label">Отправлять «Do Not Track» (DNT: 1)</div><div class="setting-sub">Просить сайты не отслеживать действия</div></div>
              <label class="switch"><input id="s-dnt" type="checkbox" checked><span class="slider"></span></label>
            </div>
            <div class="s-group-title">Разрешения движка</div>
            <div class="setting-row">
              <div><div class="setting-label">Разрешить JavaScript на сайтах</div><div class="setting-sub">Отключение ускоряет загрузку, но ломает сложные сайты</div></div>
              <label class="switch"><input id="s-js" type="checkbox" checked><span class="slider"></span></label>
            </div>
            <div class="setting-row">
              <div><div class="setting-label">Инструменты разработчика (F12)</div><div class="setting-sub">Консоль и инспектор кода</div></div>
              <label class="switch"><input id="s-devtools" type="checkbox" checked><span class="slider"></span></label>
            </div>
            <div class="setting-row">
              <div><div class="setting-label">Контекстное меню на сайтах (ПКМ)</div><div class="setting-sub">Стандартное меню Chromium</div></div>
              <label class="switch"><input id="s-ctxmenu" type="checkbox" checked><span class="slider"></span></label>
            </div>
            <div class="s-group-title">Очистка и Резервная копия</div>
            <div class="setting-row">
              <div><div class="setting-label">Данные браузера</div><div class="setting-sub">Очистка кэша, cookies или хранилища ★</div></div>
              <div style="display:flex;gap:8px;flex-wrap:wrap">
                <button id="btn-clear-cache" class="pill-btn">Кэш</button>
                <button id="btn-clear-cookies" class="pill-btn danger">Cookies</button>
                <button id="btn-clear-vault" class="pill-btn danger">Очистить ★</button>
              </div>
            </div>
            <div class="setting-row">
              <div><div class="setting-label">Экспорт и сброс</div><div class="setting-sub">Скопировать конфиг в буфер или сбросить всё</div></div>
              <div style="display:flex;gap:8px">
                <button id="btn-export" class="pill-btn">Копировать JSON</button>
                <button id="btn-reset-all" class="pill-btn danger">Сбросить всё</button>
              </div>
            </div>
          </div>

        </div>
      </section>
    </div>
  </div>

  <div id="add-modal" class="modal-backdrop">
    <div class="modal-card glass" style="width:min(420px,92%);padding:24px;display:flex;flex-direction:column;gap:14px">
      <div style="display:flex;align-items:center;justify-content:space-between">
        <h2 style="font-size:1.25em">Добавить плитку на старт</h2>
        <button id="btn-close-add" class="nav-btn glass">✕</button>
      </div>
      <input id="add-name" class="glass-input" placeholder="Название (например, YouTube)">
      <input id="add-url" class="glass-input" placeholder="Адрес (например, youtube.com)">
      <div style="display:flex;justify-content:flex-end;gap:10px;margin-top:4px">
        <button id="btn-cancel-add" class="pill-btn">Отмена</button>
        <button id="btn-save-add" class="pill-btn primary">Добавить</button>
      </div>
    </div>
  </div>

  <div id="toast-stack"></div>
)HTML";

static const wchar_t* HTML_PART_8 = LR"HTML(
<script>
const ENGINES = {
  google:     { name: "Google",     url: "https://www.google.com/search?q=" },
  yandex:     { name: "Яндекс",     url: "https://ya.ru/search/?text=" },
  duckduckgo: { name: "DuckDuckGo", url: "https://duckduckgo.com/?q=" },
  bing:       { name: "Bing",       url: "https://www.bing.com/search?q=" },
  brave:      { name: "Brave",      url: "https://search.brave.com/search?q=" },
  youtube:    { name: "YouTube",    url: "https://www.youtube.com/results?search_query=" },
  wiki:       { name: "Википедия",  url: "https://ru.wikipedia.org/w/index.php?search=" }
};
const ENGINE_KEYS = Object.keys(ENGINES);
const CAT_LABELS = { saved: "★ Избранное", work: "💼 Работа", media: "🎬 Медиа", ideas: "💡 Идеи", sessions: "📦 Сессия" };

const DEFAULT_DIALS = [
  { name: "Google",   url: "https://www.google.com" },
  { name: "YouTube",  url: "https://www.youtube.com" },
  { name: "GitHub",   url: "https://github.com" },
  { name: "Telegram", url: "https://web.telegram.org" },
  { name: "VK",       url: "https://vk.com" },
  { name: "Википедия",url: "https://ru.wikipedia.org" }
];

const DEFAULT_SETTINGS = {
  backdrop: "3", corners: "2", theme: "ice", accent: "#66b8ff",
  blur: 26, alpha: 11, tint: 46, sat: 190, spec: 44, radius: 18, uiScale: 100, compact: false,
  anim: true, animSpeed: "1", orbs: true, glare: true, tilt: true, ripple: true, loadbar: true,
  engine: "google", showGreet: true, username: "", clockStyle: "large", clockSec: false, clockDate: true,
  dialCols: "auto", dialSize: "md", wallpaper: "", wpOpacity: 45,
  zoom: 100, sleepTabs: false, forceDark: false, topMost: false, restorePin: true, ua: "desktop",
  adblock: true, dnt: true, jsEnabled: true, devTools: true, ctxMenu: true
};

let state = { activeId: 0, tabs: [] };
let knownTabIds = new Set();
let closingTabIds = new Set();
let lastNative = {};
let settings = loadJson("lg_pro_settings", DEFAULT_SETTINGS);
let dials = loadJson("lg_pro_dials", DEFAULT_DIALS);
let starVault = loadJson("lg_pro_star_vault", []);
let vaultFilterCat = "all";
let setupStep = 1;
const TOTAL_STEPS = 5;

function loadJson(key, fallback) {
  try {
    const raw = localStorage.getItem(key);
    if (!raw) return structuredClone(fallback);
    const parsed = JSON.parse(raw);
    return Array.isArray(fallback) ? parsed : Object.assign({}, fallback, parsed);
  } catch { return structuredClone(fallback); }
}
function saveJson(key, val) { try { localStorage.setItem(key, JSON.stringify(val)); } catch {} }
function post(cmd, arg1 = "") {
  if (window.chrome && window.chrome.webview) {
    window.chrome.webview.postMessage(arg1 !== "" ? `${cmd}\n${arg1}` : cmd);
  }
}
function postIfChanged(cmd, val) {
  const s = String(val);
  if (lastNative[cmd] === s) return;
  lastNative[cmd] = s;
  post(cmd, s);
}
function hexToRgb(hex) {
  const m = /^#?([a-f\d]{2})([a-f\d]{2})([a-f\d]{2})$/i.exec(hex);
  return m ? `${parseInt(m[1],16)}, ${parseInt(m[2],16)}, ${parseInt(m[3],16)}` : "102, 184, 255";
}
function showToast(text) {
  const stack = document.getElementById("toast-stack");
  const el = document.createElement("div");
  el.className = "toast glass";
  el.textContent = text;
  stack.appendChild(el);
  setTimeout(() => {
    el.style.transition = "opacity 0.25s, transform 0.25s";
    el.style.opacity = "0";
    el.style.transform = "translateY(10px) scale(0.92)";
    setTimeout(() => el.remove(), 260);
  }, 2000);
}
function resolveInput(raw) {
  const s = raw.trim();
  if (!s) return "";
  if (/^[a-zA-Z]+:\/\//.test(s)) return s;
  if (!s.includes(" ") && s.includes(".")) return "https://" + s;
  const eng = ENGINES[settings.engine] || ENGINES.google;
  return eng.url + encodeURIComponent(s);
}
function faviconUrl(url) {
  try {
    const u = new URL(url);
    return `https://www.google.com/s2/favicons?domain=${encodeURIComponent(u.hostname)}&sz=64`;
  } catch { return ""; }
}

let glareRaf = 0, lastMx = 0, lastMy = 0, lastGlareTarget = null;
document.addEventListener("mousemove", (e) => {
  if (!settings.glare) return;
  const t = e.target.closest(".glare");
  if (!t) return;
  lastGlareTarget = t; lastMx = e.clientX; lastMy = e.clientY;
  if (!glareRaf) {
    glareRaf = requestAnimationFrame(() => {
      glareRaf = 0;
      if (!lastGlareTarget) return;
      const r = lastGlareTarget.getBoundingClientRect();
      lastGlareTarget.style.setProperty("--mx", (lastMx - r.left) + "px");
      lastGlareTarget.style.setProperty("--my", (lastMy - r.top) + "px");
    });
  }
}, { passive: true });

document.addEventListener("mousedown", (e) => {
  if (!settings.ripple || !settings.anim) return;
  const btn = e.target.closest(".nav-btn, .dial-card, .pill-btn, #btn-new-tab");
  if (!btn || btn.disabled) return;
  const r = btn.getBoundingClientRect();
  const wave = document.createElement("span");
  wave.className = "ripple-wave";
  const sz = Math.max(r.width, r.height);
  wave.style.width = wave.style.height = sz + "px";
  wave.style.left = (e.clientX - r.left - sz / 2) + "px";
  wave.style.top = (e.clientY - r.top - sz / 2) + "px";
  btn.appendChild(wave);
  setTimeout(() => wave.remove(), 550);
});

document.getElementById("mac-close").onclick = () => post("WIN_CLOSE");
document.getElementById("mac-min").onclick = () => post("WIN_MIN");
document.getElementById("mac-max").onclick = () => post("WIN_MAX");
document.getElementById("top-resize-handle").addEventListener("mousedown", (e) => {
  if (e.button === 0) post("RESIZE_TOP");
});
document.getElementById("top-row").addEventListener("mousedown", (e) => {
  if (e.button !== 0) return;
  if (e.target.closest(".tab, #btn-new-tab, #mac-controls")) return;
  post("DRAG_WINDOW");
});
document.getElementById("top-row").addEventListener("dblclick", (e) => {
  if (e.target.closest(".tab, #btn-new-tab, #mac-controls")) return;
  post("WIN_MAX");
});

window.onWindowFocus = function(focused) { document.body.classList.toggle("unfocused", !focused); };
window.onWindowMaximized = function(isMax) { document.body.classList.toggle("maximized", !!isMax); };
window.onSiteVisible = function(vis) { document.body.classList.toggle("site-open", !!vis); };
)HTML";

static const wchar_t* HTML_PART_9 = LR"HTML(
function applySettings(pushNative = true) {
  const root = document.documentElement.style;
  const chromeH = settings.compact ? 80 : 96;
  root.setProperty("--chrome-h", chromeH + "px");
  root.setProperty("--glass-blur", settings.blur + "px");
  root.setProperty("--glass-alpha", (settings.alpha / 100).toFixed(3));
  root.setProperty("--tint-alpha", (settings.tint / 100).toFixed(2));
  root.setProperty("--glass-sat", settings.sat + "%");
  root.setProperty("--specular-alpha", (settings.spec / 100).toFixed(2));
  root.setProperty("--radius", settings.radius + "px");
  root.setProperty("--ui-scale", (settings.uiScale / 100).toFixed(2));
  root.setProperty("--anim-mult", settings.animSpeed);
  root.setProperty("--accent", settings.accent);
  root.setProperty("--accent-rgb", hexToRgb(settings.accent));

  const keepClasses = ["unfocused", "maximized", "site-open"].filter(c => document.body.classList.contains(c));
  document.body.className = keepClasses.join(" ");
  if (settings.theme !== "ice") document.body.classList.add("theme-" + settings.theme);
  if (settings.compact) document.body.classList.add("compact");
  if (!settings.anim) document.body.classList.add("no-anim");
  if (!settings.orbs) document.body.classList.add("no-orbs");
  if (!settings.glare) document.body.classList.add("no-glare");
  if (!settings.loadbar) document.body.classList.add("no-loadbar");

  const wp = document.getElementById("wallpaper-layer");
  if (settings.wallpaper && settings.wallpaper.trim()) {
    wp.style.backgroundImage = `url("${settings.wallpaper.trim().replace(/"/g, '\\"')}")`;
    wp.style.opacity = (settings.wpOpacity / 100).toFixed(2);
  } else {
    wp.style.backgroundImage = "none";
    wp.style.opacity = "0";
  }

  const clockBox = document.getElementById("clock-box");
  clockBox.style.display = settings.clockStyle === "off" ? "none" : "block";
  clockBox.classList.toggle("minimal", settings.clockStyle === "minimal");
  document.getElementById("clock-date").style.display = settings.clockDate ? "block" : "none";
  document.getElementById("greeting-text").style.display = settings.showGreet ? "block" : "none";
  document.getElementById("engine-pill").textContent = (ENGINES[settings.engine] || ENGINES.google).name;

  const grid = document.getElementById("dial-grid");
  grid.className = "size-" + settings.dialSize;
  const cardW = settings.dialSize === "sm" ? 98 : (settings.dialSize === "lg" ? 138 : 118);
  grid.style.maxWidth = settings.dialCols === "auto"
    ? "min(820px, 94%)"
    : `min(${Number(settings.dialCols) * (cardW + 14)}px, 94%)`;

  document.getElementById("btn-shield").classList.toggle("on", settings.adblock);

  const setVal = (id, v) => { const el = document.getElementById(id); if (el) el.value = v; };
  const setChk = (id, v) => { const el = document.getElementById(id); if (el) el.checked = !!v; };
  const setTxt = (id, v) => { const el = document.getElementById(id); if (el) el.textContent = v; };

  setVal("s-backdrop", settings.backdrop); setVal("s-corners", settings.corners);
  setVal("s-theme", settings.theme);       setVal("s-accent", settings.accent);
  setVal("s-blur", settings.blur);         setTxt("v-blur", settings.blur + "px");
  setVal("s-alpha", settings.alpha);       setTxt("v-alpha", settings.alpha + "%");
  setVal("s-tint", settings.tint);         setTxt("v-tint", settings.tint + "%");
  setVal("s-sat", settings.sat);           setTxt("v-sat", settings.sat + "%");
  setVal("s-spec", settings.spec);         setTxt("v-spec", settings.spec + "%");
  setVal("s-radius", settings.radius);     setTxt("v-radius", settings.radius + "px");
  setVal("s-uiscale", settings.uiScale);   setTxt("v-uiscale", settings.uiScale + "%");
  setChk("s-compact", settings.compact);

  setChk("s-anim", settings.anim);         setVal("s-anim-speed", settings.animSpeed);
  setChk("s-orbs", settings.orbs);         setChk("s-glare", settings.glare);
  setChk("s-tilt", settings.tilt);         setChk("s-ripple", settings.ripple);
  setChk("s-loadbar", settings.loadbar);

  setVal("s-engine", settings.engine);     setChk("s-show-greet", settings.showGreet);
  setVal("s-username", settings.username); setVal("s-clock-style", settings.clockStyle);
  setChk("s-clock-sec", settings.clockSec);setChk("s-clock-date", settings.clockDate);
  setVal("s-dial-cols", settings.dialCols);setVal("s-dial-size", settings.dialSize);
  setVal("s-wallpaper", settings.wallpaper);
  setVal("s-wpop", settings.wpOpacity);    setTxt("v-wpop", settings.wpOpacity + "%");

  setVal("s-zoom", settings.zoom);         setTxt("v-zoom", settings.zoom + "%");
  setChk("s-sleep", settings.sleepTabs);   setChk("s-force-dark", settings.forceDark);
  setChk("s-topmost", settings.topMost);   setChk("s-restore-pin", settings.restorePin);
  setVal("s-ua", settings.ua);

  setChk("s-adblock", settings.adblock);   setChk("s-dnt", settings.dnt);
  setChk("s-js", settings.jsEnabled);      setChk("s-devtools", settings.devTools);
  setChk("s-ctxmenu", settings.ctxMenu);

  updateClock();
  saveJson("lg_pro_settings", settings);

  if (pushNative) {
    postIfChanged("TOP_HEIGHT", chromeH);
    postIfChanged("BACKDROP", settings.backdrop);
    postIfChanged("CORNERS", settings.corners);
    postIfChanged("BORDER_COLOR", settings.accent);
    postIfChanged("TOPMOST", settings.topMost ? "1" : "0");
    postIfChanged("ZOOM", settings.zoom);
    postIfChanged("SLEEP_TABS", settings.sleepTabs ? "1" : "0");
    postIfChanged("FORCE_DARK", settings.forceDark ? "1" : "0");
    postIfChanged("ADBLOCK", settings.adblock ? "1" : "0");
    postIfChanged("DNT", settings.dnt ? "1" : "0");
    postIfChanged("JS_ENABLED", settings.jsEnabled ? "1" : "0");
    postIfChanged("DEVTOOLS", settings.devTools ? "1" : "0");
    postIfChanged("CTX_MENU", settings.ctxMenu ? "1" : "0");
    postIfChanged("USER_AGENT", settings.ua);
  }
}

function updateClock() {
  if (document.body.classList.contains("site-open")) return;
  const now = new Date();
  const opts = { hour: "2-digit", minute: "2-digit" };
  if (settings.clockSec) opts.second = "2-digit";
  document.getElementById("clock-time").textContent = now.toLocaleTimeString("ru-RU", opts);
  document.getElementById("clock-date").textContent =
    now.toLocaleDateString("ru-RU", { weekday: "long", day: "numeric", month: "long" });

  const h = now.getHours();
  let g = h < 6 ? "Доброй ночи" : h < 12 ? "Доброе утро" : h < 18 ? "Добрый день" : "Добрый вечер";
  if (settings.username && settings.username.trim()) g += ", " + settings.username.trim();
  document.getElementById("greeting-text").textContent = g;
}
setInterval(updateClock, 1000);

function updateStarBadge() {
  document.getElementById("star-count").textContent = String(starVault.length);
  const active = state.tabs.find(t => t.id === state.activeId);
  const isSaved = active && !active.isHome && active.url &&
    starVault.some(item => item.type === "tab" && item.url === active.url);
  document.getElementById("btn-star").classList.toggle("saved", !!isSaved);
}

function renderVault() {
  updateStarBadge();
  const list = document.getElementById("vault-list");
  const q = document.getElementById("vault-search").value.trim().toLowerCase();
  list.innerHTML = "";

  const filtered = starVault.filter(item => {
    if (vaultFilterCat === "sessions" && item.type !== "session") return false;
    if (vaultFilterCat !== "all" && vaultFilterCat !== "sessions") {
      if (item.type !== "tab" || item.cat !== vaultFilterCat) return false;
    }
    if (q) {
      const hay = (item.title + " " + (item.url || "") + " " +
        (item.tabs ? item.tabs.map(x => x.title + " " + x.url).join(" ") : "")).toLowerCase();
      if (!hay.includes(q)) return false;
    }
    return true;
  });

  if (filtered.length === 0) {
    list.innerHTML = `<div class="vault-empty">
      <div style="font-size:32px;opacity:0.6">★</div>
      <div style="font-size:1.05em;font-weight:600;color:var(--text)">В хранилище пока пусто</div>
      <div>Нажми «Сохранить текущую» или «Сохранить все вкладки», чтобы отложить их сюда отдельно от стартового экрана.</div>
    </div>`;
    return;
  }

  filtered.forEach(item => {
    const row = document.createElement("div");
    row.className = "vault-item";
    const dt = new Date(item.createdAt).toLocaleString("ru-RU", { day:"2-digit", month:"2-digit", hour:"2-digit", minute:"2-digit" });

    if (item.type === "session") {
      row.innerHTML = `
        <div class="vault-ico">📦</div>
        <div class="vault-info"><div class="vault-name"></div><div class="vault-meta"></div></div>
        <span class="vault-tag">${item.tabs.length} вкл.</span>
        <button class="pill-btn primary btn-v-open-all">Открыть все</button>
        <button class="pill-btn danger btn-v-del">✕</button>`;
      row.querySelector(".vault-name").textContent = item.title;
      row.querySelector(".vault-meta").textContent = `${dt} • ${item.tabs.map(t => t.title).slice(0, 3).join(", ")}`;
      const openSession = () => {
        item.tabs.forEach((t, i) => post(i === 0 ? "OPEN_TAB" : "OPEN_TAB_BG", t.url));
        closeAllModals();
        showToast(`Восстановлено вкладок: ${item.tabs.length}`);
      };
      row.querySelector(".vault-info").onclick = openSession;
      row.querySelector(".btn-v-open-all").onclick = openSession;
      row.querySelector(".btn-v-del").onclick = () => {
        starVault = starVault.filter(x => x.id !== item.id);
        saveJson("lg_pro_star_vault", starVault);
        renderVault();
      };
    } else {
      const ico = faviconUrl(item.url);
      row.innerHTML = `
        <div class="vault-ico">${ico ? `<img src="${ico}" onerror="this.remove()">` : "🌐"}</div>
        <div class="vault-info"><div class="vault-name"></div><div class="vault-meta"></div></div>
        <span class="vault-tag">${CAT_LABELS[item.cat] || "★ Избранное"}</span>
        <button class="pill-btn btn-v-here">Здесь</button>
        <button class="pill-btn primary btn-v-new">↗ Новая</button>
        <button class="pill-btn danger btn-v-del">✕</button>`;
      row.querySelector(".vault-name").textContent = item.title || item.url;
      row.querySelector(".vault-meta").textContent = `${dt} • ${item.url}`;
      row.querySelector(".vault-info").onclick = () => { post("OPEN_TAB", item.url); closeAllModals(); };
      row.querySelector(".btn-v-new").onclick = () => { post("OPEN_TAB", item.url); closeAllModals(); };
      row.querySelector(".btn-v-here").onclick = () => { post("NAV", item.url); closeAllModals(); };
      row.querySelector(".btn-v-del").onclick = () => {
        starVault = starVault.filter(x => x.id !== item.id);
        saveJson("lg_pro_star_vault", starVault);
        renderVault();
      };
    }
    list.appendChild(row);
  });
}

function saveCurrentTabToVault() {
  const active = state.tabs.find(t => t.id === state.activeId);
  if (!active || active.isHome || !active.url) { showToast("Сначала открой сайт"); return; }
  if (starVault.some(x => x.type === "tab" && x.url === active.url)) { showToast("Вкладка уже в хранилище ★"); return; }
  starVault.unshift({
    id: Date.now() + Math.random(), type: "tab",
    title: active.title || active.url, url: active.url,
    cat: document.getElementById("vq-cat").value || "saved", createdAt: Date.now()
  });
  saveJson("lg_pro_star_vault", starVault);
  renderVault();
  showToast("Сохранено в хранилище ★");
}

function saveAllTabsToVault() {
  const openTabs = state.tabs.filter(t => !t.isHome && t.url).map(t => ({ title: t.title || t.url, url: t.url }));
  if (openTabs.length === 0) { showToast("Нет открытых сайтов"); return; }
  const nowStr = new Date().toLocaleString("ru-RU", { day:"2-digit", month:"short", hour:"2-digit", minute:"2-digit" });
  starVault.unshift({
    id: Date.now() + Math.random(), type: "session",
    title: `Сессия от ${nowStr}`, tabs: openTabs, createdAt: Date.now()
  });
  saveJson("lg_pro_star_vault", starVault);
  renderVault();
  showToast(`Сохранена сессия (${openTabs.length} вкл.)`);
}
)HTML";

static const wchar_t* HTML_PART_10 = LR"HTML(
function attachTilt(card) {
  let raf = 0, cx = 0, cy = 0;
  card.addEventListener("mousemove", (e) => {
    if (!settings.tilt || !settings.anim) return;
    cx = e.clientX; cy = e.clientY;
    if (!raf) {
      raf = requestAnimationFrame(() => {
        raf = 0;
        const r = card.getBoundingClientRect();
        const x = (cx - r.left) / r.width - 0.5;
        const y = (cy - r.top) / r.height - 0.5;
        card.style.transform = `perspective(520px) rotateX(${(-y * 14).toFixed(1)}deg) rotateY(${(x * 14).toFixed(1)}deg) translateY(-5px) scale(1.04)`;
      });
    }
  }, { passive: true });
  card.addEventListener("mouseleave", () => { if (raf) { cancelAnimationFrame(raf); raf = 0; } card.style.transform = ""; });
}

function renderDials() {
  const grid = document.getElementById("dial-grid");
  grid.innerHTML = "";
  dials.forEach((d, idx) => {
    const card = document.createElement("div");
    card.className = "dial-card glass glare";
    card.style.animationDelay = (idx * 30) + "ms";
    const ico = faviconUrl(d.url);
    card.innerHTML = `
      <button class="dial-del" title="Удалить">✕</button>
      <div class="dial-icon">${ico ? `<img src="${ico}" onerror="this.remove()">` : "✦"}</div>
      <div class="dial-name"></div>`;
    card.querySelector(".dial-name").textContent = d.name;
    card.querySelector(".dial-del").onclick = (e) => {
      e.stopPropagation();
      dials.splice(idx, 1);
      saveJson("lg_pro_dials", dials);
      renderDials();
      showToast("Плитка удалена");
    };
    card.onclick = () => post("NAV", d.url);
    attachTilt(card);
    grid.appendChild(card);
  });

  const addCard = document.createElement("div");
  addCard.className = "dial-card glass glare";
  addCard.style.animationDelay = (dials.length * 30) + "ms";
  addCard.innerHTML = `<div class="dial-icon" style="font-size:22px">+</div><div class="dial-name">Добавить</div>`;
  addCard.onclick = () => openModal("add-modal");
  attachTilt(addCard);
  grid.appendChild(addCard);
}

function requestCloseTab(tabId) {
  const tabObj = state.tabs.find(t => t.id === tabId);
  if (!tabObj || tabObj.pinned || closingTabIds.has(tabId)) return;
  closingTabIds.add(tabId);
  const el = document.querySelector(`.tab[data-id="${tabId}"]`);
  if (el && settings.anim) {
    el.classList.add("closing");
    const delay = Math.max(40, Math.round(230 * Number(settings.animSpeed)));
    setTimeout(() => {
      closingTabIds.delete(tabId);
      post("CLOSE_TAB", String(tabId));
    }, delay);
  } else {
    closingTabIds.delete(tabId);
    post("CLOSE_TAB", String(tabId));
  }
}

const tabDomMap = new Map();
function renderTabs() {
  const strip = document.getElementById("tab-strip");
  const aliveIds = new Set(state.tabs.map(t => t.id));

  for (const [id, el] of tabDomMap.entries()) {
    if (!aliveIds.has(id)) {
      el.remove();
      tabDomMap.delete(id);
      knownTabIds.delete(id);
    }
  }

  let sep = strip.querySelector(".pin-sep");
  let plus = document.getElementById("btn-new-tab");
  let spacer = document.getElementById("drag-spacer");
  if (!plus) {
    plus = document.createElement("button");
    plus.id = "btn-new-tab"; plus.className = "glass glare";
    plus.textContent = "+"; plus.title = "Новая вкладка (Ctrl+T)";
    plus.onclick = () => post("NEW_TAB");
  }
  if (!spacer) {
    spacer = document.createElement("div");
    spacer.id = "drag-spacer";
  }

  let hadPinned = false, sepPlaced = false;
  const orderedNodes = [];

  state.tabs.forEach(t => {
    if (t.pinned) hadPinned = true;
    else if (hadPinned && !sepPlaced) {
      if (!sep) { sep = document.createElement("div"); sep.className = "pin-sep"; }
      orderedNodes.push(sep);
      sepPlaced = true;
    }

    let el = tabDomMap.get(t.id);
    if (!el) {
      el = document.createElement("div");
      el.className = "tab glare" + (!knownTabIds.has(t.id) ? " is-new" : "");
      el.dataset.id = String(t.id);
      el.innerHTML = `
        <div class="tab-icon"></div>
        <div class="tab-title"></div>
        <div class="tab-actions">
          <button class="tab-mini-btn btn-pin" title="Закрепить">📌</button>
          <button class="tab-mini-btn btn-close" title="Закрыть">✕</button>
        </div>`;
      const tid = t.id;
      el.onclick = () => post("SELECT_TAB", String(tid));
      el.oncontextmenu = (e) => { e.preventDefault(); post("PIN_TAB", String(tid)); };
      el.onauxclick = (e) => { if (e.button === 1) requestCloseTab(tid); };
      el.querySelector(".btn-pin").onclick = (e) => { e.stopPropagation(); post("PIN_TAB", String(tid)); };
      el.querySelector(".btn-close").onclick = (e) => { e.stopPropagation(); requestCloseTab(tid); };
      el.addEventListener("animationend", () => el.classList.remove("is-new"), { once: true });
      tabDomMap.set(t.id, el);
      knownTabIds.add(t.id);
    }

    el.classList.toggle("active", t.id === state.activeId);
    el.classList.toggle("pinned", !!t.pinned);
    el.title = t.pinned ? `${t.title} (ПКМ — открепить)` : `${t.title} (ПКМ — закрепить)`;
    el.querySelector(".btn-pin").title = t.pinned ? "Открепить" : "Закрепить";

    const titleEl = el.querySelector(".tab-title");
    const nextTitle = t.title || "Новая вкладка";
    if (titleEl.textContent !== nextTitle) titleEl.textContent = nextTitle;

    const iconKey = t.isLoading ? "spin" : (t.isHome ? "home" : faviconUrl(t.url));
    if (el.dataset.iconKey !== iconKey) {
      el.dataset.iconKey = iconKey;
      const icoBox = el.querySelector(".tab-icon");
      if (t.isLoading) icoBox.innerHTML = `<div class="tab-spinner"></div>`;
      else if (t.isHome) icoBox.textContent = "✦";
      else icoBox.innerHTML = `<img src="${iconKey}" onerror="this.parentNode.textContent='🌐'">`;
    }

    orderedNodes.push(el);
  });

  if (!sepPlaced && sep) sep.remove();
  orderedNodes.push(plus, spacer);

  orderedNodes.forEach((node, i) => {
    if (strip.children[i] !== node) strip.insertBefore(node, strip.children[i] || null);
  });
}

window.onBlockedCount = function(n) { document.getElementById("shield-num").textContent = String(n); };

window.onNativeState = function(newState) {
  state = newState;
  renderTabs();
  updateStarBadge();

  const pinnedList = state.tabs.filter(t => t.pinned && t.url).map(t => ({ url: t.url, title: t.title }));
  saveJson("lg_pro_pinned", pinnedList);

  const active = state.tabs.find(t => t.id === state.activeId);
  if (!active) return;

  const omni = document.getElementById("omnibox");
  if (document.activeElement !== omni) omni.value = active.isHome ? "" : active.url;
  document.getElementById("btn-back").disabled = !active.canGoBack;
  document.getElementById("btn-fwd").disabled = !active.canGoForward;
  document.getElementById("site-badge").textContent =
    active.isHome ? "✦" : (active.url.startsWith("https://") ? "🔒" : "🌐");
  document.getElementById("home-view").classList.toggle("hidden", !active.isHome);
  document.getElementById("load-bar").classList.toggle("active", !!active.isLoading);
  document.getElementById("btn-reload").textContent = active.isLoading ? "✕" : "↻";
  if (active.isHome) updateClock();
};

let overlayCloseTimer = null;
function openModal(id) {
  clearTimeout(overlayCloseTimer);
  document.querySelectorAll(".modal-backdrop").forEach(m => { if (m.id !== id) m.classList.remove("open"); });
  post("OVERLAY", "1");
  requestAnimationFrame(() => document.getElementById(id).classList.add("open"));
}
function closeAllModals() {
  document.querySelectorAll(".modal-backdrop").forEach(m => m.classList.remove("open"));
  clearTimeout(overlayCloseTimer);
  const delay = settings.anim ? Math.round(220 * Number(settings.animSpeed)) : 0;
  overlayCloseTimer = setTimeout(() => {
    if (!document.querySelector(".modal-backdrop.open")) post("OVERLAY", "0");
  }, delay);
}

function syncSetupWizardUI() {
  document.getElementById("w-username").value = settings.username || "";
  document.getElementById("w-engine").value = settings.engine;
  document.getElementById("w-backdrop").value = settings.backdrop;
  document.getElementById("w-accent").value = settings.accent;
  document.getElementById("w-blur").value = settings.blur;
  document.getElementById("w-clock").value = settings.clockStyle;
  document.getElementById("w-compact").checked = settings.compact;
  document.getElementById("w-adblock").checked = settings.adblock;
  document.getElementById("w-darkweb").checked = settings.forceDark;
  document.getElementById("w-sleep").checked = settings.sleepTabs;
  document.getElementById("w-restore-pin").checked = settings.restorePin;
  document.querySelectorAll("#w-theme-grid .preset-tile").forEach(t => {
    t.classList.toggle("active", t.dataset.theme === settings.theme);
  });
}
function showSetupStep(step) {
  setupStep = Math.max(1, Math.min(TOTAL_STEPS, step));
  document.querySelectorAll(".setup-step").forEach(s => s.classList.toggle("active", Number(s.dataset.step) === setupStep));
  document.getElementById("setup-progress-fill").style.width = ((setupStep / TOTAL_STEPS) * 100) + "%";
  document.querySelectorAll("#setup-dots .s-dot").forEach((d, idx) => d.classList.toggle("active", idx + 1 === setupStep));
  document.getElementById("btn-setup-prev").style.display = setupStep > 1 ? "inline-block" : "none";
  document.getElementById("btn-setup-next").textContent = setupStep === TOTAL_STEPS ? "Начать пользоваться ✦" : "Далее →";
  if (setupStep === TOTAL_STEPS) {
    const engName = (ENGINES[settings.engine] || ENGINES.google).name;
    document.getElementById("w-summary").textContent =
      `Тема: ${settings.theme} • Поиск: ${engName} • Блокировщик: ${settings.adblock ? "вкл" : "выкл"} • Сон вкладок: ${settings.sleepTabs ? "вкл" : "выкл"}`;
  }
}
function openSetupWizard() { syncSetupWizardUI(); showSetupStep(1); openModal("setup-modal"); }
function finishSetupWizard() {
  try { localStorage.setItem("lg_pro_setup_done", "1"); } catch {}
  closeAllModals();
  showToast("Настройка завершена! ✦");
}

document.getElementById("btn-setup-next").onclick = () => setupStep < TOTAL_STEPS ? showSetupStep(setupStep + 1) : finishSetupWizard();
document.getElementById("btn-setup-prev").onclick = () => showSetupStep(setupStep - 1);
document.getElementById("btn-setup-skip").onclick = finishSetupWizard;

document.getElementById("w-username").oninput = (e) => { settings.username = e.target.value; applySettings(false); };
document.getElementById("w-engine").onchange = (e) => { settings.engine = e.target.value; applySettings(false); };
document.getElementById("w-backdrop").onchange = (e) => { settings.backdrop = e.target.value; applySettings(true); };
document.getElementById("w-accent").oninput = (e) => { settings.accent = e.target.value; applySettings(true); };
document.getElementById("w-blur").oninput = (e) => { settings.blur = Number(e.target.value); applySettings(false); };
document.getElementById("w-clock").onchange = (e) => { settings.clockStyle = e.target.value; applySettings(false); };
document.getElementById("w-compact").onchange = (e) => { settings.compact = e.target.checked; applySettings(true); };
document.getElementById("w-adblock").onchange = (e) => { settings.adblock = e.target.checked; applySettings(true); };
document.getElementById("w-darkweb").onchange = (e) => { settings.forceDark = e.target.checked; applySettings(true); };
document.getElementById("w-sleep").onchange = (e) => { settings.sleepTabs = e.target.checked; applySettings(true); };
document.getElementById("w-restore-pin").onchange = (e) => { settings.restorePin = e.target.checked; applySettings(false); };
document.getElementById("w-anim-preset").onchange = (e) => {
  const v = e.target.value;
  if (v === "full") { settings.anim = true; settings.orbs = true; settings.glare = true; settings.tilt = true; settings.ripple = true; }
  else if (v === "balanced") { settings.anim = true; settings.orbs = false; settings.glare = true; settings.tilt = false; settings.ripple = true; }
  else { settings.anim = false; settings.orbs = false; settings.glare = false; settings.tilt = false; settings.ripple = false; }
  applySettings(false);
};
document.querySelectorAll("#w-theme-grid .preset-tile").forEach(tile => {
  tile.onclick = () => {
    settings.theme = tile.dataset.theme;
    document.querySelectorAll("#w-theme-grid .preset-tile").forEach(t => t.classList.remove("active"));
    tile.classList.add("active");
    applySettings(false);
  };
});

document.getElementById("btn-star").onclick = () => {
  if (document.getElementById("vault-modal").classList.contains("open")) { closeAllModals(); return; }
  renderVault(); openModal("vault-modal");
};
document.getElementById("btn-close-vault").onclick = closeAllModals;
document.getElementById("vault-modal").onclick = (e) => { if (e.target.id === "vault-modal") closeAllModals(); };
document.getElementById("btn-save-cur-tab").onclick = saveCurrentTabToVault;
document.getElementById("btn-save-all-tabs").onclick = saveAllTabsToVault;
document.getElementById("vault-search").oninput = renderVault;
document.querySelectorAll(".vault-chip").forEach(chip => {
  chip.onclick = () => {
    document.querySelectorAll(".vault-chip").forEach(c => c.classList.remove("active"));
    chip.classList.add("active");
    vaultFilterCat = chip.dataset.cat;
    renderVault();
  };
});
document.getElementById("btn-vq-add").onclick = () => {
  const title = document.getElementById("vq-title").value.trim();
  const rawUrl = document.getElementById("vq-url").value.trim();
  if (!rawUrl) return;
  const url = /^https?:\/\//i.test(rawUrl) ? rawUrl : "https://" + rawUrl;
  starVault.unshift({
    id: Date.now() + Math.random(), type: "tab",
    title: title || url.replace(/^https?:\/\//, ""),
    url, cat: document.getElementById("vq-cat").value || "saved", createdAt: Date.now()
  });
  document.getElementById("vq-title").value = "";
  document.getElementById("vq-url").value = "";
  saveJson("lg_pro_star_vault", starVault);
  renderVault();
  showToast("Добавлено в хранилище ★");
};

const PANE_TITLES = {
  "pane-glass": "Стекло и Внешний вид", "pane-anim": "Анимации и Физика",
  "pane-home": "Стартовая страница", "pane-engine": "Браузер и Движок", "pane-privacy": "Приватность и Данные"
};
document.querySelectorAll(".s-tab-btn").forEach(btn => {
  btn.onclick = () => {
    document.querySelectorAll(".s-tab-btn").forEach(b => b.classList.remove("active"));
    document.querySelectorAll(".s-pane").forEach(p => p.classList.remove("active"));
    btn.classList.add("active");
    const pid = btn.dataset.pane;
    document.getElementById(pid).classList.add("active");
    document.getElementById("settings-title").textContent = PANE_TITLES[pid] || "Настройки";
    document.getElementById("settings-scroll").scrollTop = 0;
  };
});

document.getElementById("btn-back").onclick = () => post("BACK");
document.getElementById("btn-fwd").onclick = () => post("FORWARD");
document.getElementById("btn-reload").onclick = () => {
  const active = state.tabs.find(t => t.id === state.activeId);
  post(active && active.isLoading ? "STOP" : "RELOAD");
};
document.getElementById("btn-home").onclick = () => post("HOME");
document.getElementById("btn-settings").onclick = () => {
  if (document.getElementById("settings-modal").classList.contains("open")) closeAllModals();
  else openModal("settings-modal");
};
document.getElementById("btn-close-settings").onclick = closeAllModals;
document.getElementById("settings-modal").onclick = (e) => { if (e.target.id === "settings-modal") closeAllModals(); };
document.getElementById("add-modal").onclick = (e) => { if (e.target.id === "add-modal") closeAllModals(); };
document.getElementById("btn-close-add").onclick = closeAllModals;
document.getElementById("btn-cancel-add").onclick = closeAllModals;
document.getElementById("btn-rerun-setup").onclick = openSetupWizard;

document.getElementById("btn-shield").onclick = () => {
  settings.adblock = !settings.adblock;
  applySettings(true);
  showToast(settings.adblock ? "Блокировщик рекламы включён" : "Блокировщик рекламы выключен");
};
document.getElementById("engine-pill").onclick = () => {
  const idx = (ENGINE_KEYS.indexOf(settings.engine) + 1) % ENGINE_KEYS.length;
  settings.engine = ENGINE_KEYS[idx];
  applySettings(false);
  showToast("Поисковик: " + ENGINES[settings.engine].name);
};
document.getElementById("btn-save-add").onclick = () => {
  const name = document.getElementById("add-name").value.trim();
  const rawUrl = document.getElementById("add-url").value.trim();
  if (!rawUrl) return;
  const url = /^https?:\/\//i.test(rawUrl) ? rawUrl : "https://" + rawUrl;
  dials.push({ name: name || url.replace(/^https?:\/\//, ""), url });
  saveJson("lg_pro_dials", dials);
  document.getElementById("add-name").value = "";
  document.getElementById("add-url").value = "";
  renderDials();
  closeAllModals();
  showToast("Плитка добавлена на старт");
};

document.getElementById("omnibox").addEventListener("keydown", (e) => {
  if (e.key === "Enter") { const url = resolveInput(e.target.value); if (url) { e.target.blur(); post("NAV", url); } }
});
document.getElementById("home-search").addEventListener("keydown", (e) => {
  if (e.key === "Enter") { const url = resolveInput(e.target.value); if (url) { e.target.value = ""; post("NAV", url); } }
});
document.getElementById("home-search-go").onclick = () => {
  const inp = document.getElementById("home-search");
  const url = resolveInput(inp.value);
  if (url) { inp.value = ""; post("NAV", url); }
};

function bindControl(id, key, type = "value", native = true) {
  const el = document.getElementById(id);
  if (!el) return;
  const ev = (type === "range" || type === "color" || type === "text") ? "input" : "change";
  el.addEventListener(ev, () => {
    if (type === "bool") settings[key] = el.checked;
    else if (type === "range") settings[key] = Number(el.value);
    else settings[key] = el.value;
    applySettings(native);
  });
}

bindControl("s-backdrop", "backdrop", "value", true);
bindControl("s-corners", "corners", "value", true);
bindControl("s-theme", "theme", "value", false);
bindControl("s-accent", "accent", "color", true);
bindControl("s-blur", "blur", "range", false);
bindControl("s-alpha", "alpha", "range", false);
bindControl("s-tint", "tint", "range", false);
bindControl("s-sat", "sat", "range", false);
bindControl("s-spec", "spec", "range", false);
bindControl("s-radius", "radius", "range", false);
bindControl("s-uiscale", "uiScale", "range", false);
bindControl("s-compact", "compact", "bool", true);
bindControl("s-anim", "anim", "bool", false);
bindControl("s-anim-speed", "animSpeed", "value", false);
bindControl("s-orbs", "orbs", "bool", false);
bindControl("s-glare", "glare", "bool", false);
bindControl("s-tilt", "tilt", "bool", false);
bindControl("s-ripple", "ripple", "bool", false);
bindControl("s-loadbar", "loadbar", "bool", false);
bindControl("s-engine", "engine", "value", false);
bindControl("s-show-greet", "showGreet", "bool", false);
bindControl("s-username", "username", "text", false);
bindControl("s-clock-style", "clockStyle", "value", false);
bindControl("s-clock-sec", "clockSec", "bool", false);
bindControl("s-clock-date", "clockDate", "bool", false);
bindControl("s-dial-cols", "dialCols", "value", false);
bindControl("s-dial-size", "dialSize", "value", false);
bindControl("s-wallpaper", "wallpaper", "text", false);
bindControl("s-wpop", "wpOpacity", "range", false);
bindControl("s-zoom", "zoom", "range", true);
bindControl("s-sleep", "sleepTabs", "bool", true);
bindControl("s-force-dark", "forceDark", "bool", true);
bindControl("s-topmost", "topMost", "bool", true);
bindControl("s-restore-pin", "restorePin", "bool", false);
bindControl("s-ua", "ua", "value", true);
bindControl("s-adblock", "adblock", "bool", true);
bindControl("s-dnt", "dnt", "bool", true);
bindControl("s-js", "jsEnabled", "bool", true);
bindControl("s-devtools", "devTools", "bool", true);
bindControl("s-ctxmenu", "ctxMenu", "bool", true);

document.getElementById("btn-reset-dials").onclick = () => { dials = structuredClone(DEFAULT_DIALS); saveJson("lg_pro_dials", dials); renderDials(); showToast("Плитки сброшены"); };
document.getElementById("btn-clear-cache").onclick = () => { post("CLEAR_CACHE"); showToast("Кэш очищен"); };
document.getElementById("btn-clear-cookies").onclick = () => { post("CLEAR_COOKIES"); showToast("Cookies удалены"); };
document.getElementById("btn-clear-vault").onclick = () => { starVault = []; saveJson("lg_pro_star_vault", starVault); renderVault(); showToast("Хранилище ★ очищено"); };
document.getElementById("btn-export").onclick = async () => {
  try { await navigator.clipboard.writeText(JSON.stringify({ settings, dials, starVault }, null, 2)); showToast("Профиль скопирован"); }
  catch { showToast("Не удалось скопировать"); }
};
document.getElementById("btn-reset-all").onclick = () => { settings = structuredClone(DEFAULT_SETTINGS); applySettings(true); showToast("Настройки сброшены"); };

window.addEventListener("keydown", (e) => {
  if (e.key === "Escape") { if (!document.getElementById("setup-modal").classList.contains("open")) closeAllModals(); }
  if (e.ctrlKey && e.key.toLowerCase() === "t") { e.preventDefault(); post("NEW_TAB"); }
  if (e.ctrlKey && e.key.toLowerCase() === "d") { e.preventDefault(); renderVault(); openModal("vault-modal"); }
  if (e.ctrlKey && e.key.toLowerCase() === "l") { e.preventDefault(); const o = document.getElementById("omnibox"); o.focus(); o.select(); }
  if (e.ctrlKey && e.key === ",") { e.preventDefault(); openModal("settings-modal"); }
  if (e.ctrlKey && e.key.toLowerCase() === "w") { e.preventDefault(); requestCloseTab(state.activeId); }
});

renderDials();
updateStarBadge();
applySettings(true);
post("UI_READY");

if (settings.restorePin) {
  const savedPins = loadJson("lg_pro_pinned", []);
  savedPins.forEach(p => { if (p && p.url) post("CREATE_PINNED", `${p.url}\t${p.title || p.url}`); });
}
if (!localStorage.getItem("lg_pro_setup_done")) {
  setTimeout(openSetupWizard, 180);
}
</script>
</body>
</html>)HTML";

// ============================================================================
// Вспомогательные функции C++
// ============================================================================

std::string WideToUtf8(const std::wstring& wstr) {
    if (wstr.empty()) return {};
    int size = WideCharToMultiByte(CP_UTF8, 0, wstr.data(), (int)wstr.size(), nullptr, 0, nullptr, nullptr);
    std::string res(size, 0);
    WideCharToMultiByte(CP_UTF8, 0, wstr.data(), (int)wstr.size(), &res[0], size, nullptr, nullptr);
    return res;
}

std::wstring ToLowerW(std::wstring s) {
    for (auto& c : s) c = (wchar_t)towlower(c);
    return s;
}

bool IsAdUrl(const std::wstring& uri) {
    std::wstring low = ToLowerW(uri);
    for (const wchar_t* pat : AD_PATTERNS) {
        if (low.find(pat) != std::wstring::npos) return true;
    }
    return false;
}

std::wstring EscapeJson(const std::wstring& s) {
    std::wstring out;
    out.reserve(s.size() + 8);
    for (wchar_t c : s) {
        switch (c) {
        case L'"':  out += L"\\\""; break;
        case L'\\': out += L"\\\\"; break;
        case L'\n': out += L"\\n";  break;
        case L'\r': out += L"\\r";  break;
        case L'\t': out += L"\\t";  break;
        default: if (c >= 0x20) out += c; break;
        }
    }
    return out;
}

std::wstring GetFullUiHtml() {
    return std::wstring(HTML_PART_1) + HTML_PART_2 + HTML_PART_3 + HTML_PART_4
        + HTML_PART_5 + HTML_PART_6 + HTML_PART_7 + HTML_PART_8 + HTML_PART_9 + HTML_PART_10;
}

std::wstring PrepareUiFolder() {
    std::wstring folder;
    PWSTR appData = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &appData)) && appData) {
        folder = std::wstring(appData) + L"\\LiquidGlassBrowserUI";
        CoTaskMemFree(appData);
    }
    else {
        wchar_t tmp[MAX_PATH];
        GetTempPathW(MAX_PATH, tmp);
        folder = std::wstring(tmp) + L"LiquidGlassBrowserUI";
    }
    CreateDirectoryW(folder.c_str(), nullptr);

    std::string utf8 = WideToUtf8(GetFullUiHtml());
    std::wstring indexPath = folder + L"\\index.html";
    std::ofstream f(indexPath, std::ios::binary | std::ios::trunc);
    if (f.is_open()) {
        f.write(utf8.data(), utf8.size());
        f.close();
    }
    return folder;
}

std::shared_ptr<BrowserTab> FindTab(int id) {
    for (auto& t : g_tabs) if (t->id == id) return t;
    return nullptr;
}

void ApplyBackdrop(HWND hWnd, int backdropType) {
    BOOL darkMode = TRUE;
    DwmSetWindowAttribute(hWnd, 20, &darkMode, sizeof(darkMode));
    DwmSetWindowAttribute(hWnd, 38, &backdropType, sizeof(backdropType));
    MARGINS margins = (backdropType == 1) ? MARGINS{ 0, 0, 0, 0 } : MARGINS{ -1, -1, -1, -1 };
    DwmExtendFrameIntoClientArea(hWnd, &margins);
    InvalidateRect(hWnd, nullptr, TRUE);
}

void ApplyWindowCorners(HWND hWnd, int pref) {
    DwmSetWindowAttribute(hWnd, 33, &pref, sizeof(pref));
}

void ApplyWindowBorderColor(HWND hWnd, const std::wstring& hex) {
    if (hex.size() == 7 && hex[0] == L'#') {
        unsigned int r = wcstoul(hex.substr(1, 2).c_str(), nullptr, 16);
        unsigned int g = wcstoul(hex.substr(3, 2).c_str(), nullptr, 16);
        unsigned int b = wcstoul(hex.substr(5, 2).c_str(), nullptr, 16);
        COLORREF col = RGB(r, g, b);
        DwmSetWindowAttribute(hWnd, 34, &col, sizeof(col));
    }
}

void ApplyTopMost(HWND hWnd, bool topMost) {
    SetWindowPos(hWnd, topMost ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0,
        SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
}

std::wstring GetUaString(const std::wstring& mode) {
    if (mode == L"macos")
        return L"Mozilla/5.0 (Macintosh; Intel Mac OS X 14_5) AppleWebKit/605.1.15 (KHTML, like Gecko) Version/17.5 Safari/605.1.15";
    if (mode == L"iphone")
        return L"Mozilla/5.0 (iPhone; CPU iPhone OS 18_0 like Mac OS X) AppleWebKit/605.1.15 (KHTML, like Gecko) Version/18.0 Mobile/15E148 Safari/604.1";
    if (mode == L"android")
        return L"Mozilla/5.0 (Linux; Android 15; Pixel 9 Pro) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/131.0.0.0 Mobile Safari/537.36";
    return L"";
}

void ApplyEngineSettingsToTab(std::shared_ptr<BrowserTab> tab) {
    if (!tab) return;
    if (tab->controller) tab->controller->put_ZoomFactor(g_zoomFactor);
    if (!tab->webview) return;

    ComPtr<ICoreWebView2Settings> s;
    if (SUCCEEDED(tab->webview->get_Settings(&s)) && s) {
        s->put_IsScriptEnabled(g_jsEnabled ? TRUE : FALSE);
        s->put_AreDevToolsEnabled(g_devToolsEnabled ? TRUE : FALSE);
        s->put_AreDefaultContextMenusEnabled(g_ctxMenuEnabled ? TRUE : FALSE);
    }

    tab->webview->CallDevToolsProtocolMethod(
        L"Emulation.setAutoDarkModeOverride",
        g_forceDark ? L"{\"enabled\":true}" : L"{\"enabled\":false}",
        nullptr);

    std::wstring ua = GetUaString(g_userAgentMode);
    std::wstring uaJson = L"{\"userAgent\":\"" + EscapeJson(ua) + L"\"}";
    tab->webview->CallDevToolsProtocolMethod(L"Emulation.setUserAgentOverride", uaJson.c_str(), nullptr);
}

void ApplyEngineSettingsToAll() {
    for (auto& t : g_tabs) ApplyEngineSettingsToTab(t);
}

void PushBlockedCount(bool force) {
    if (!g_uiReady || !g_uiWebview) return;
    ULONGLONG now = GetTickCount64();
    if (!force && now - g_lastBlockedPush < 250) return;
    g_lastBlockedPush = now;
    std::wstring js = L"window.onBlockedCount(" + std::to_wstring(g_blockedCount) + L");";
    g_uiWebview->ExecuteScript(js.c_str(), nullptr);
}

void SuspendTabIfNeeded(std::shared_ptr<BrowserTab> t) {
    if (!g_sleepTabs || !t || !t->webview || t->isSuspended || t->pinned) return;
    ComPtr<ICoreWebView2_3> wv3;
    if (SUCCEEDED(t->webview->QueryInterface(IID_PPV_ARGS(&wv3))) && wv3) {
        std::weak_ptr<BrowserTab> wt = t;
        wv3->TrySuspend(Callback<ICoreWebView2TrySuspendCompletedHandler>(
            [wt](HRESULT hr, BOOL isSuccessful) -> HRESULT {
                if (SUCCEEDED(hr) && isSuccessful) {
                    if (auto ptr = wt.lock()) ptr->isSuspended = true;
                }
                return S_OK;
            }).Get());
    }
}

void ResumeTabIfNeeded(std::shared_ptr<BrowserTab> t) {
    if (!t || !t->webview || !t->isSuspended) return;
    ComPtr<ICoreWebView2_3> wv3;
    if (SUCCEEDED(t->webview->QueryInterface(IID_PPV_ARGS(&wv3))) && wv3) {
        wv3->Resume();
        t->isSuspended = false;
    }
}

void UpdateLayout() {
    if (!g_hWnd || !g_uiController) return;

    RECT rc;
    GetClientRect(g_hWnd, &rc);

    UINT dpi = GetDpiForWindow(g_hWnd);
    int topBarPx = MulDiv(g_topBarHeight, dpi, 96);

    auto activeTab = FindTab(g_activeTabId);
    bool showFullUi = g_overlayOpen || !activeTab || activeTab->isHome;
    bool siteVisible = !showFullUi;

    if (g_uiReady && g_uiWebview && siteVisible != g_lastSiteVisible) {
        g_lastSiteVisible = siteVisible;
        g_uiWebview->ExecuteScript(siteVisible ? L"window.onSiteVisible(true);" : L"window.onSiteVisible(false);", nullptr);
    }

    if (showFullUi) {
        g_uiController->put_Bounds(rc);
        for (auto& t : g_tabs) {
            if (t->controller) t->controller->put_IsVisible(FALSE);
        }
    }
    else {
        RECT uiRect = rc;
        uiRect.bottom = topBarPx;
        g_uiController->put_Bounds(uiRect);

        RECT webRect = rc;
        webRect.top = topBarPx;

        for (auto& t : g_tabs) {
            if (!t->controller) continue;
            if (t->id == g_activeTabId) {
                ResumeTabIfNeeded(t);
                t->controller->put_Bounds(webRect);
                t->controller->put_IsVisible(TRUE);
            }
            else {
                t->controller->put_IsVisible(FALSE);
                SuspendTabIfNeeded(t);
            }
        }
    }
}

void SyncUiState() {
    if (!g_uiReady || !g_uiWebview) return;

    std::wstring js = L"window.onNativeState({activeId:" + std::to_wstring(g_activeTabId) + L",tabs:[";
    for (size_t i = 0; i < g_tabs.size(); ++i) {
        const auto& t = g_tabs[i];
        if (i > 0) js += L",";
        js += L"{id:" + std::to_wstring(t->id)
            + L",title:\"" + EscapeJson(t->title) + L"\""
            + L",url:\"" + EscapeJson(t->url) + L"\""
            + L",pinned:" + (t->pinned ? L"true" : L"false")
            + L",isHome:" + (t->isHome ? L"true" : L"false")
            + L",isLoading:" + (t->isLoading ? L"true" : L"false")
            + L",canGoBack:" + (t->canGoBack ? L"true" : L"false")
            + L",canGoForward:" + (t->canGoForward ? L"true" : L"false")
            + L"}";
    }
    js += L"]});";
    g_uiWebview->ExecuteScript(js.c_str(), nullptr);
}

void CreateTabWebView(std::shared_ptr<BrowserTab> tab, const std::wstring& initialUrl) {
    if (!g_env) return;
    std::weak_ptr<BrowserTab> weakTab = tab;

    g_env->CreateCoreWebView2Controller(g_hWnd,
        Callback<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler>(
            [weakTab, initialUrl](HRESULT hr, ICoreWebView2Controller* controller) -> HRESULT {
                auto t = weakTab.lock();
                if (FAILED(hr) || !controller || !t) {
                    if (controller) controller->Close();
                    return S_OK;
                }

                t->controller = controller;
                controller->get_CoreWebView2(&t->webview);
                t->webview->AddWebResourceRequestedFilter(L"*", COREWEBVIEW2_WEB_RESOURCE_CONTEXT_ALL);

                EventRegistrationToken tok;
                t->webview->add_WebResourceRequested(
                    Callback<ICoreWebView2WebResourceRequestedEventHandler>(
                        [](ICoreWebView2*, ICoreWebView2WebResourceRequestedEventArgs* args) -> HRESULT {
                            ComPtr<ICoreWebView2WebResourceRequest> req;
                            if (FAILED(args->get_Request(&req)) || !req) return S_OK;

                            if (g_dntEnabled) {
                                ComPtr<ICoreWebView2HttpRequestHeaders> headers;
                                if (SUCCEEDED(req->get_Headers(&headers)) && headers) headers->SetHeader(L"DNT", L"1");
                            }
                            if (g_adBlockEnabled) {
                                LPWSTR uri = nullptr;
                                if (SUCCEEDED(req->get_Uri(&uri)) && uri) {
                                    std::wstring u(uri);
                                    CoTaskMemFree(uri);
                                    if (IsAdUrl(u)) {
                                        ComPtr<ICoreWebView2WebResourceResponse> resp;
                                        if (g_env && SUCCEEDED(g_env->CreateWebResourceResponse(nullptr, 403, L"Blocked", L"", &resp))) {
                                            args->put_Response(resp.Get());
                                            g_blockedCount++;
                                            PushBlockedCount(false);
                                        }
                                    }
                                }
                            }
                            return S_OK;
                        }).Get(), &tok);

                t->webview->add_NavigationStarting(
                    Callback<ICoreWebView2NavigationStartingEventHandler>(
                        [weakTab](ICoreWebView2*, ICoreWebView2NavigationStartingEventArgs*) -> HRESULT {
                            auto tabPtr = weakTab.lock();
                            if (!tabPtr) return S_OK;
                            tabPtr->isLoading = true;
                            SyncUiState();
                            return S_OK;
                        }).Get(), &tok);

                t->webview->add_NavigationCompleted(
                    Callback<ICoreWebView2NavigationCompletedEventHandler>(
                        [weakTab](ICoreWebView2*, ICoreWebView2NavigationCompletedEventArgs*) -> HRESULT {
                            auto tabPtr = weakTab.lock();
                            if (!tabPtr) return S_OK;
                            tabPtr->isLoading = false;
                            PushBlockedCount(true);
                            SyncUiState();
                            return S_OK;
                        }).Get(), &tok);

                t->webview->add_SourceChanged(
                    Callback<ICoreWebView2SourceChangedEventHandler>(
                        [weakTab](ICoreWebView2* sender, ICoreWebView2SourceChangedEventArgs*) -> HRESULT {
                            auto tabPtr = weakTab.lock();
                            if (!tabPtr) return S_OK;
                            LPWSTR uri = nullptr;
                            if (SUCCEEDED(sender->get_Source(&uri)) && uri) {
                                tabPtr->url = uri;
                                CoTaskMemFree(uri);
                            }
                            BOOL back = FALSE, fwd = FALSE;
                            sender->get_CanGoBack(&back);
                            sender->get_CanGoForward(&fwd);
                            tabPtr->canGoBack = (back == TRUE);
                            tabPtr->canGoForward = (fwd == TRUE);
                            SyncUiState();
                            return S_OK;
                        }).Get(), &tok);

                t->webview->add_DocumentTitleChanged(
                    Callback<ICoreWebView2DocumentTitleChangedEventHandler>(
                        [weakTab](ICoreWebView2* sender, IUnknown*) -> HRESULT {
                            auto tabPtr = weakTab.lock();
                            if (!tabPtr) return S_OK;
                            LPWSTR title = nullptr;
                            if (SUCCEEDED(sender->get_DocumentTitle(&title)) && title) {
                                if (wcslen(title) > 0) tabPtr->title = title;
                                CoTaskMemFree(title);
                            }
                            SyncUiState();
                            return S_OK;
                        }).Get(), &tok);

                t->webview->add_NewWindowRequested(
                    Callback<ICoreWebView2NewWindowRequestedEventHandler>(
                        [](ICoreWebView2*, ICoreWebView2NewWindowRequestedEventArgs* args) -> HRESULT {
                            args->put_Handled(TRUE);
                            LPWSTR uri = nullptr;
                            if (SUCCEEDED(args->get_Uri(&uri)) && uri) {
                                std::wstring target(uri);
                                CoTaskMemFree(uri);
                                CreateNewTab(target, true);
                            }
                            return S_OK;
                        }).Get(), &tok);

                t->webview->add_HistoryChanged(
                    Callback<ICoreWebView2HistoryChangedEventHandler>(
                        [weakTab](ICoreWebView2* sender, IUnknown*) -> HRESULT {
                            auto tabPtr = weakTab.lock();
                            if (!tabPtr) return S_OK;
                            BOOL back = FALSE, fwd = FALSE;
                            sender->get_CanGoBack(&back);
                            sender->get_CanGoForward(&fwd);
                            tabPtr->canGoBack = (back == TRUE);
                            tabPtr->canGoForward = (fwd == TRUE);
                            SyncUiState();
                            return S_OK;
                        }).Get(), &tok);

                ApplyEngineSettingsToTab(t);
                UpdateLayout();
                if (!initialUrl.empty()) t->webview->Navigate(initialUrl.c_str());
                return S_OK;
            }).Get());
}

void CreateNewTab(const std::wstring& url, bool activate, bool pinned, const std::wstring& customTitle) {
    auto tab = std::make_shared<BrowserTab>();
    tab->id = g_nextTabId++;
    tab->pinned = pinned;
    if (url.empty()) {
        tab->isHome = true;
        tab->title = L"Новая вкладка";
    }
    else {
        tab->isHome = false;
        tab->url = url;
        tab->title = customTitle.empty() ? url : customTitle;
    }
    g_tabs.push_back(tab);

    if (pinned) {
        std::stable_partition(g_tabs.begin(), g_tabs.end(),
            [](const std::shared_ptr<BrowserTab>& t) { return t->pinned; });
    }
    if (activate) {
        g_activeTabId = tab->id;
        g_overlayOpen = false;
    }
    if (!url.empty()) CreateTabWebView(tab, url);
    UpdateLayout();
    SyncUiState();
}

void SelectTab(int tabId) {
    if (!FindTab(tabId)) return;
    g_activeTabId = tabId;
    g_overlayOpen = false;
    UpdateLayout();
    SyncUiState();
}

void CloseTab(int tabId) {
    auto it = std::find_if(g_tabs.begin(), g_tabs.end(),
        [tabId](const std::shared_ptr<BrowserTab>& t) { return t->id == tabId; });
    if (it == g_tabs.end()) return;

    if ((*it)->controller) {
        (*it)->controller->Close();
        (*it)->controller = nullptr;
        (*it)->webview = nullptr;
    }

    size_t idx = (size_t)(it - g_tabs.begin());
    g_tabs.erase(it);

    if (g_tabs.empty()) {
        CreateNewTab(L"", true);
        return;
    }
    if (g_activeTabId == tabId) {
        if (idx >= g_tabs.size()) idx = g_tabs.size() - 1;
        g_activeTabId = g_tabs[idx]->id;
    }
    UpdateLayout();
    SyncUiState();
}

void TogglePinTab(int tabId) {
    auto tab = FindTab(tabId);
    if (!tab) return;
    tab->pinned = !tab->pinned;
    std::stable_partition(g_tabs.begin(), g_tabs.end(),
        [](const std::shared_ptr<BrowserTab>& t) { return t->pinned; });
    SyncUiState();
}

void NavigateActiveTab(const std::wstring& url) {
    auto tab = FindTab(g_activeTabId);
    if (!tab || url.empty()) return;

    tab->isHome = false;
    tab->url = url;
    if (tab->title == L"Новая вкладка") tab->title = url;
    g_overlayOpen = false;

    if (!tab->webview) CreateTabWebView(tab, url);
    else { ResumeTabIfNeeded(tab); tab->webview->Navigate(url.c_str()); }
    UpdateLayout();
    SyncUiState();
}

void HandleUiMessage(const std::wstring& msg) {
    std::wstring cmd = msg;
    std::wstring arg;
    size_t nl = msg.find(L'\n');
    if (nl != std::wstring::npos) {
        cmd = msg.substr(0, nl);
        arg = msg.substr(nl + 1);
    }

    if (cmd == L"UI_READY") {
        g_uiReady = true;
        if (g_tabs.empty()) CreateNewTab(L"", true);
        else SyncUiState();
        if (g_hWnd && g_uiWebview) {
            bool isMax = IsZoomed(g_hWnd) != FALSE;
            g_uiWebview->ExecuteScript(isMax ? L"window.onWindowMaximized(true);" : L"window.onWindowMaximized(false);", nullptr);
        }
    }
    else if (cmd == L"DRAG_WINDOW") {
        ReleaseCapture();
        SendMessageW(g_hWnd, WM_NCLBUTTONDOWN, HTCAPTION, 0);
    }
    else if (cmd == L"RESIZE_TOP") {
        if (!IsZoomed(g_hWnd)) {
            ReleaseCapture();
            SendMessageW(g_hWnd, WM_NCLBUTTONDOWN, HTTOP, 0);
        }
    }
    else if (cmd == L"WIN_CLOSE") {
        PostMessageW(g_hWnd, WM_CLOSE, 0, 0);
    }
    else if (cmd == L"WIN_MIN") {
        ShowWindow(g_hWnd, SW_MINIMIZE);
    }
    else if (cmd == L"WIN_MAX") {
        ShowWindow(g_hWnd, IsZoomed(g_hWnd) ? SW_RESTORE : SW_MAXIMIZE);
    }
    else if (cmd == L"NEW_TAB") {
        CreateNewTab(L"", true);
    }
    else if (cmd == L"OPEN_TAB" && !arg.empty()) {
        CreateNewTab(arg, true);
    }
    else if (cmd == L"OPEN_TAB_BG" && !arg.empty()) {
        CreateNewTab(arg, false);
    }
    else if (cmd == L"CREATE_PINNED" && !arg.empty()) {
        size_t sep = arg.find(L'\t');
        std::wstring u = (sep == std::wstring::npos) ? arg : arg.substr(0, sep);
        std::wstring t = (sep == std::wstring::npos) ? u : arg.substr(sep + 1);
        CreateNewTab(u, false, true, t);
    }
    else if (cmd == L"SELECT_TAB" && !arg.empty()) {
        SelectTab(_wtoi(arg.c_str()));
    }
    else if (cmd == L"CLOSE_TAB" && !arg.empty()) {
        CloseTab(_wtoi(arg.c_str()));
    }
    else if (cmd == L"PIN_TAB" && !arg.empty()) {
        TogglePinTab(_wtoi(arg.c_str()));
    }
    else if (cmd == L"NAV" && !arg.empty()) {
        NavigateActiveTab(arg);
    }
    else if (cmd == L"BACK") {
        auto t = FindTab(g_activeTabId);
        if (t && t->webview && !t->isHome) t->webview->GoBack();
    }
    else if (cmd == L"FORWARD") {
        auto t = FindTab(g_activeTabId);
        if (t && t->webview && !t->isHome) t->webview->GoForward();
    }
    else if (cmd == L"RELOAD") {
        auto t = FindTab(g_activeTabId);
        if (t && t->webview && !t->isHome) t->webview->Reload();
    }
    else if (cmd == L"STOP") {
        auto t = FindTab(g_activeTabId);
        if (t && t->webview && !t->isHome) t->webview->Stop();
    }
    else if (cmd == L"HOME") {
        auto t = FindTab(g_activeTabId);
        if (t) {
            t->isHome = true; t->isLoading = false;
            t->title = L"Новая вкладка"; t->url = L"";
            t->canGoBack = false; t->canGoForward = false;
            g_overlayOpen = false;
            UpdateLayout();
            SyncUiState();
        }
    }
    else if (cmd == L"OVERLAY" && !arg.empty()) {
        g_overlayOpen = (arg == L"1");
        UpdateLayout();
    }
    else if (cmd == L"TOP_HEIGHT" && !arg.empty()) {
        int h = _wtoi(arg.c_str());
        if (h >= 60 && h <= 140) { g_topBarHeight = h; UpdateLayout(); }
    }
    else if (cmd == L"BACKDROP" && !arg.empty()) {
        ApplyBackdrop(g_hWnd, _wtoi(arg.c_str()));
    }
    else if (cmd == L"CORNERS" && !arg.empty()) {
        ApplyWindowCorners(g_hWnd, _wtoi(arg.c_str()));
    }
    else if (cmd == L"BORDER_COLOR" && !arg.empty()) {
        ApplyWindowBorderColor(g_hWnd, arg);
    }
    else if (cmd == L"TOPMOST" && !arg.empty()) {
        ApplyTopMost(g_hWnd, arg == L"1");
    }
    else if (cmd == L"ZOOM" && !arg.empty()) {
        int pct = _wtoi(arg.c_str());
        if (pct >= 50 && pct <= 200) { g_zoomFactor = pct / 100.0; ApplyEngineSettingsToAll(); }
    }
    else if (cmd == L"SLEEP_TABS" && !arg.empty()) {
        g_sleepTabs = (arg == L"1");
        if (!g_sleepTabs) { for (auto& t : g_tabs) ResumeTabIfNeeded(t); }
    }
    else if (cmd == L"FORCE_DARK" && !arg.empty()) {
        g_forceDark = (arg == L"1"); ApplyEngineSettingsToAll();
    }
    else if (cmd == L"ADBLOCK" && !arg.empty()) {
        g_adBlockEnabled = (arg == L"1");
    }
    else if (cmd == L"DNT" && !arg.empty()) {
        g_dntEnabled = (arg == L"1");
    }
    else if (cmd == L"JS_ENABLED" && !arg.empty()) {
        g_jsEnabled = (arg == L"1"); ApplyEngineSettingsToAll();
    }
    else if (cmd == L"DEVTOOLS" && !arg.empty()) {
        g_devToolsEnabled = (arg == L"1"); ApplyEngineSettingsToAll();
    }
    else if (cmd == L"CTX_MENU" && !arg.empty()) {
        g_ctxMenuEnabled = (arg == L"1"); ApplyEngineSettingsToAll();
    }
    else if (cmd == L"USER_AGENT" && !arg.empty()) {
        g_userAgentMode = arg; ApplyEngineSettingsToAll();
    }
    else if (cmd == L"CLEAR_CACHE") {
        if (g_uiWebview) g_uiWebview->CallDevToolsProtocolMethod(L"Network.clearBrowserCache", L"{}", nullptr);
        for (auto& t : g_tabs) if (t->webview) t->webview->CallDevToolsProtocolMethod(L"Network.clearBrowserCache", L"{}", nullptr);
    }
    else if (cmd == L"CLEAR_COOKIES") {
        if (g_uiWebview) g_uiWebview->CallDevToolsProtocolMethod(L"Network.clearBrowserCookies", L"{}", nullptr);
        for (auto& t : g_tabs) if (t->webview) t->webview->CallDevToolsProtocolMethod(L"Network.clearBrowserCookies", L"{}", nullptr);
    }
}

// ============================================================================
// Точка входа и безрамочное Win32 окно (macOS-style)
// ============================================================================

int APIENTRY wWinMain(_In_ HINSTANCE hInstance,
    _In_opt_ HINSTANCE hPrevInstance,
    _In_ LPWSTR lpCmdLine,
    _In_ int nCmdShow)
{
    UNREFERENCED_PARAMETER(hPrevInstance);
    UNREFERENCED_PARAMETER(lpCmdLine);

    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    MyRegisterClass(hInstance);

    if (!InitInstance(hInstance, nCmdShow)) return FALSE;

    MSG msg;
    while (GetMessage(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }

    CoUninitialize();
    return (int)msg.wParam;
}

ATOM MyRegisterClass(HINSTANCE hInstance) {
    WNDCLASSEXW wcex = {};
    wcex.cbSize = sizeof(WNDCLASSEXW);
    wcex.style = CS_HREDRAW | CS_VREDRAW;
    wcex.lpfnWndProc = WndProc;
    wcex.hInstance = hInstance;
    wcex.hIconSm = LoadIcon(hInstance, MAKEINTRESOURCE(IDI_SMALL));
    wcex.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wcex.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
    wcex.lpszClassName = szWindowClass;
    wcex.hIconSm = LoadIcon(hInstance, MAKEINTRESOURCE(IDI_SMALL));
    return RegisterClassExW(&wcex);
}

BOOL InitInstance(HINSTANCE hInstance, int nCmdShow) {
    hInst = hInstance;

    g_hWnd = CreateWindowW(
        szWindowClass, szTitle, WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, 0, 1360, 880,
        nullptr, nullptr, hInstance, nullptr);

    if (!g_hWnd) return FALSE;

    ApplyBackdrop(g_hWnd, 3);
    ApplyWindowCorners(g_hWnd, 2);

    SetWindowPos(g_hWnd, nullptr, 0, 0, 0, 0,
        SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);

    ShowWindow(g_hWnd, nCmdShow);
    UpdateWindow(g_hWnd);

    std::wstring uiFolder = PrepareUiFolder();

    CreateCoreWebView2EnvironmentWithOptions(nullptr, nullptr, nullptr,
        Callback<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler>(
            [uiFolder](HRESULT hr, ICoreWebView2Environment* env) -> HRESULT {
                if (FAILED(hr) || !env) return hr;
                g_env = env;

                env->CreateCoreWebView2Controller(g_hWnd,
                    Callback<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler>(
                        [uiFolder](HRESULT hr, ICoreWebView2Controller* controller) -> HRESULT {
                            if (FAILED(hr) || !controller) return hr;

                            g_uiController = controller;
                            controller->get_CoreWebView2(&g_uiWebview);

                            ComPtr<ICoreWebView2Controller2> ctrl2;
                            if (SUCCEEDED(controller->QueryInterface(IID_PPV_ARGS(&ctrl2)))) {
                                COREWEBVIEW2_COLOR transparent = { 0, 0, 0, 0 };
                                ctrl2->put_DefaultBackgroundColor(transparent);
                            }

                            ComPtr<ICoreWebView2Settings> settings;
                            if (SUCCEEDED(g_uiWebview->get_Settings(&settings))) {
                                settings->put_AreDefaultContextMenusEnabled(FALSE);
                                settings->put_IsStatusBarEnabled(FALSE);
                                settings->put_IsZoomControlEnabled(FALSE);
                            }

                            EventRegistrationToken tok;
                            g_uiWebview->add_WebMessageReceived(
                                Callback<ICoreWebView2WebMessageReceivedEventHandler>(
                                    [](ICoreWebView2*, ICoreWebView2WebMessageReceivedEventArgs* args) -> HRESULT {
                                        LPWSTR raw = nullptr;
                                        if (SUCCEEDED(args->TryGetWebMessageAsString(&raw)) && raw) {
                                            HandleUiMessage(raw);
                                            CoTaskMemFree(raw);
                                        }
                                        return S_OK;
                                    }).Get(), &tok);

                            ComPtr<ICoreWebView2_3> wv3;
                            if (SUCCEEDED(g_uiWebview->QueryInterface(IID_PPV_ARGS(&wv3)))) {
                                wv3->SetVirtualHostNameToFolderMapping(
                                    L"glass.ui", uiFolder.c_str(),
                                    COREWEBVIEW2_HOST_RESOURCE_ACCESS_KIND_ALLOW);
                                g_uiWebview->Navigate(L"https://glass.ui/index.html");
                            }
                            else {
                                g_uiWebview->NavigateToString(GetFullUiHtml().c_str());
                            }

                            UpdateLayout();
                            return S_OK;
                        }).Get());
                return S_OK;
            }).Get());

    return TRUE;
}

LRESULT CALLBACK WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
    case WM_NCCALCSIZE:
        if (wParam == TRUE) {
            NCCALCSIZE_PARAMS* p = reinterpret_cast<NCCALCSIZE_PARAMS*>(lParam);
            LONG origTop = p->rgrc[0].top;
            DefWindowProcW(hWnd, message, wParam, lParam);
            if (IsZoomed(hWnd)) {
                int pad = GetSystemMetrics(SM_CYFRAME) + GetSystemMetrics(SM_CXPADDEDBORDER);
                p->rgrc[0].top = origTop + pad;
            }
            else {
                p->rgrc[0].top = origTop;
            }
            return 0;
        }
        break;

    case WM_ACTIVATE:
        if (g_uiReady && g_uiWebview) {
            bool active = (LOWORD(wParam) != WA_INACTIVE);
            g_uiWebview->ExecuteScript(active ? L"window.onWindowFocus(true);" : L"window.onWindowFocus(false);", nullptr);
        }
        break;

    case WM_SIZE:
        UpdateLayout();
        if (g_uiReady && g_uiWebview) {
            bool isMax = IsZoomed(hWnd) != FALSE;
            g_uiWebview->ExecuteScript(isMax ? L"window.onWindowMaximized(true);" : L"window.onWindowMaximized(false);", nullptr);
        }
        break;

    case WM_ERASEBKGND:
    {
        HDC hdc = (HDC)wParam;
        RECT rc;
        GetClientRect(hWnd, &rc);
        FillRect(hdc, &rc, (HBRUSH)GetStockObject(BLACK_BRUSH));
        return 1;
    }

    case WM_DESTROY:
        for (auto& t : g_tabs) if (t->controller) t->controller->Close();
        g_tabs.clear();
        if (g_uiController) g_uiController->Close();
        PostQuitMessage(0);
        break;

    default:
        return DefWindowProc(hWnd, message, wParam, lParam);
    }
    return 0;
}