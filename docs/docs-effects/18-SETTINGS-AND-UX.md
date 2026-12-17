# 18 — Settings and UX

Preserve existing Velora design system, typography, spacing, theme, localization and interactions. Do not redesign overview, settings framework or branding for effects. Actual framework audited; GPUI is only a candidate.

## UX-01: Proposed navigation

```text
Settings
  General / Appearance / Overview (existing)
  Atmosphere
    Seasonal / Weather / Ambient / Living Desktop / Festive
  Motion / Cursor / Automation / Effect Studio
  Performance / Accessibility / Privacy / Advanced
```

Fit existing navigation rather than force these names. Show only implemented features; research ideas must not appear as functional controls. Early release should expose a clear effect selector, preview/description and compact settings; additional catalog pages progressive. Provide status (Off, Starting, Running, Paused with reason, Error), never show Running when overlay hidden due to fault.

## UX-02: Required settings

Master switch (proposed default off for existing users), individual effect toggles, preset selection, density/intensity, size, speed, opacity, wind, quality and FPS cap, accumulation and taskbar, cursor interaction, per-monitor scope, excluded apps, fullscreen/game pause, battery saver, Reduce Motion, reset defaults, preset management. Controls applicable per effect; hide or disable irrelevant controls with reason. Zero density must mean no new particles; reset and clear deposits distinguish persistent setting vs runtime. Motion/Cursor independent toggles, compositional limits visible. User may instantly turn all off without navigation through Studio.

## UX-03: Accessibility

Keyboard-operable controls and accessible names, focus order, contrast, localized labels and value units, accessible error messages. Do not rely only on color. Honor system Reduce Motion/animation preference where supported, and provide override to further reduce/off; system safety and flash-off win. Default subtle opacity/density, no strobing, lightning flashes off. Avoid covering taskbar controls, titlebar buttons and text; effect exclusions configurable. Spotlight is explicit opt-in with quick exit. No audio by default or implied.

## UX-04: Persistence

Use existing settings infrastructure with separate versioned namespace/defaults. Preserve unknown unrelated settings and existing AppData identity; migration backup and atomic writes, recover on invalid/sudden shutdown. Do not change installer/startup/registry/AppUserModelID just to add effects. Debounce sliders and persist at reasonable boundaries, apply lightweight live updates through immutable config revision; expensive GPU recreation only when needed. Invalid settings fallback to safe off/last-known-good and visible error. Store no raw HWNDs, pointer or window activity. Monitor identities must tolerate unplug and fallback to selected eligible displays; app exclusions use minimal identity and remain local.

## UX-05: User scenarios

Existing user upgrades: overview identical, effects off, prior settings intact. User enables E01 and adjusts density: preview/actual reflect settings without lag. User excludes app: overlay ceases in excluded region, app remains blocker for other deposits. User opens overview: Paused status, restore after close. User disables during transition: no resume. User imports broken preset: descriptive error, existing settings unchanged. User switches dark/light theme or high DPI: native settings remain legible. Test quick toggle, keyboard, mixed DPI, focus, localization including Vietnamese display names hoa mai/hoa đào.

