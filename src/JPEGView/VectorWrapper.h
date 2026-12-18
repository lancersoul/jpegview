#pragma once

#include "ProcessParams.h"

// Rasterizes vector image formats (SVG, SVGZ, EMF and WMF) into the same
// 32 bpp top-down BGRA DIB format that is used for all other image formats.
class CVectorReader {
public:
	// Loads a vector file and renders it at a resolution suited to the current view.
	// The returned buffer is allocated with new[] and must be deleted by the caller.
	// Returns NULL and leaves nWidth/nHeight untouched if the file cannot be decoded.
	static void* Load(LPCTSTR sFileName, EImageFormat eImageFormat, const CProcessParams& processParams,
		COLORREF background, int& nWidth, int& nHeight);
};
