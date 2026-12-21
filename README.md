[![License: GPL v2](https://img.shields.io/badge/License-GPL%20v2-blue)](./LICENSE.txt) [![OS Support](https://img.shields.io/badge/Windows-XP%20%7C%207%20%7C%208%20%7C%2010%20%7C%2011-blue)](#)

# JPEGView - Image Viewer and Editor

This is a personal fork of [sylikc/jpegview](https://github.com/sylikc/jpegview), which continues the legacy of JPEGView by David Kleiner. It is not the official upstream release.

## Description

JPEGView is a lean, fast and highly configurable image viewer/editor with a minimal GUI.

### Formats Supported

JPEGView has built-in support the following formats:

* Popular: JPEG, GIF
* Lossless: BMP, PNG, TIFF, PSD
* Web: WEBP, JXL, HEIF/HEIC, AVIF
* Vector: SVG, SVGZ (LunaSVG, including text), EMF, WMF (re-rendered on zoom, read-only)
* Legacy: TGA, WDP, HDP, JXR
* Camera RAW formats:
  * Adobe (DNG), Canon (CRW, CR2, CR3), Nikon (NEF, NRW), Sony (ARW, SR2)
  * Olympus (ORF), Panasonic (RW2), Fujifilm (RAF)
  * Sigma (X3F), Pentax (PEF), Minolta (MRW), Kodak (KDC, DCR)
  * A full list is available here: [LibRaw supported cameras](https://www.libraw.org/supported-cameras)

Many additional formats are supported by Windows Imaging Component (WIC)

### Basic Image Editor

Basic on-the-fly image processing is provided - allowing adjusting typical parameters:

* sharpness
* color balance
* rotation
* perspective
* contrast
* local under-exposure/over-exposure

### Other Features

* Small and fast, uses AVX2/SSE2 and up to 4 CPU cores
* High quality resampling filter, preserving sharpness of images
* Basic image processing tools can be applied realtime during viewing
* Movie/Slideshow mode - to play folder of JPEGs as movie

## AI-Assisted Modifications

> **Disclosure:** The modifications in this fork were produced with AI assistance. 本仓库的修改由 AI 制作。

This fork (`lancersoul/jpegview`) contains changes authored with the assistance of an AI coding agent under human direction and review:

* **AI agent / model:** WorkBuddy AI agent, DeepSeek-V4.1-Flash
* **Date:** December 2026
* **Branch:** `feat/vector-image-support`
* **Scope of changes:**
  * Vector image support: SVG/SVGZ (rendered by the bundled LunaSVG/PlutoVG) and EMF/WMF (rendered via GDI+), with on-demand re-rasterization on zoom/pan and read-only protection (no editing or saving).
  * Bundled third-party components: LunaSVG 3.5.0 and PlutoVG 1.3.3 (MIT license), and zlib 1.3 headers (zlib license). Their original license files are kept in the repository under `src/JPEGView/lunasvg/` and `src/JPEGView/libpng-apng/include/`.
  * Fixes: SVG `<text>`/CJK font fallback rendering, SVGZ gzip decompression, INI settings loading, and build/project file updates.
* **Provenance:** AI involvement is recorded in the commit history with an `AI-Assisted-By` trailer. The human maintainer remains responsible for reviewing, building, testing and accepting these changes.

Upstream authorship and licensing of JPEGView (GPL v2) are unchanged.

# Installation

This repository is a personal fork and does **not** publish official binaries, an installer, or package-manager releases. It is not submitted to WinGet, PortableApps, Scoop, Chocolatey or Npackd, and no prebuilt MSI/ZIP is provided in this repository.

## Build from source

Build the project yourself following [COMPILING.txt](COMPILING.txt). The build produces a portable `JPEGView.exe`; the `Config` folder and the bundled runtime DLLs need to be next to the executable.

For the original project's official downloads and package-manager listings, see the upstream repository [sylikc/jpegview](https://github.com/sylikc/jpegview). Those builds do not contain the changes in this fork.

## System Requirements

* 64-bit version: Windows 7/8/10/11 64-bit or later
* 32-bit version: Windows 7 or later

## What's New

* See the fork's commit history: [commits on master](https://github.com/lancersoul/jpegview/commits/master)
* See [CHANGELOG.txt](CHANGELOG.txt) for the upstream release history.

# Localization

By default, the language is auto-detected to match your Windows Locale.  All the text in the menus and user interface should show in your language.  To override the auto-detection, manually set `Language` option in `JPEGView.ini`

JPEGView is currently translated/localized to 28 languages:

| INI Option | Language |
| ---------- | -------- |
| be | Belarusian |
| bg | Bulgarian |
| cs | Czech |
| de | German |
| el | Greek, Modern |
| es-ar | Spanish (Argentina) |
| es | Spanish |
| eu | Basque |
| fi | Finnish |
| fr | French (Français) |
| hu | Hungarian |
| it | Italian |
| ja | Japanese (日本語) |
| ko | Korean (한국어) |
| pl | Polish |
| pt-br | Portuguese (Brazilian) |
| pt | Portuguese |
| ro | Romanian |
| ru | Russian (Русский) |
| sk | Slovak |
| sl | Slovenian (Slovenščina) |
| sr | Serbian (српски) |
| sv | Swedish |
| ta | Tamil |
| tr | Turkish (Türkçe) |
| uk | Ukrainian (Українська) |
| zh-tw | Chinese, Traditional (繁體中文) |
| zh | Chinese, Simplified (简体中文) |

See the [Localization wiki page](https://github.com/sylikc/jpegview/wiki/Localization#localization-status) for translation status for each language.

# Help / Documentation

The JPEGView documentation is a little out of the date at the moment, but should still give a good summary of the features.

This [readme.html](https://htmlpreview.github.io/?https://github.com/sylikc/jpegview/blob/master/src/JPEGView/Config/readme.html) is part of the JPEGView package.

# Brief History

This GitHub repo continues the legacy (is a "fork") of the excellent project [JPEGView by David Kleiner](https://sourceforge.net/projects/jpegview/).  Unfortunately, starting in 2020, the SourceForge project has essentially been abandoned, with the last update being [2018-02-24 (1.0.37)](https://sourceforge.net/projects/jpegview/files/jpegview/).  It's an excellent lightweight image viewer that I use almost daily!

The starting point for this repo was a direct clone from SourceForge SVN to GitHub Git.  By continuing this way, it retains all previous commits and all original author comments.

I'm hoping with this project, some devs might help me keep the project alive!  It's been awhile, and could use some new features or updates.  Looking forward to the community making suggestions, and devs will help with some do pull requests as some of the image code is quite a learning curve for me to pick it up. -sylikc

## Special Thanks

Special thanks to [qbnu](https://github.com/qbnu) for adding additional codec support!
* Animated WebP
* Animated PNG
* JPEG XL with animation support
* HEIF/HEIC/AVIF support
* QOI support
* ICC Profile support for WebP, JPEG XL, HEIF/HEIC, AVIF
* LibRaw support (all updated RAW formats, such as CR3)
* Photoshop PSD support

Thanks to all the _translators_ which keep JPEGView strings up-to-date in different languages!  See [CHANGELOG.txt](https://github.com/sylikc/jpegview/blob/master/CHANGELOG.txt) to find credits for translators at each release!
