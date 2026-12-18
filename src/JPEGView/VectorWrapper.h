#pragma once

#include "ProcessParams.h"

// Parsed vector image that can be rendered on demand at any target resolution.
class CVectorImage {
public:
	virtual ~CVectorImage() {}

	// Intrinsic dimensions of the vector in its own coordinate units.
	virtual void GetIntrinsicSize(double& dWidth, double& dHeight) const = 0;

	// Renders the clipping rectangle of the image scaled to fullTargetSize.
	// clippingSize is the output DIB size, targetOffset the offset of the clipping
	// rectangle within fullTargetSize. Returns a top-down 32 bpp BGRA DIB allocated
	// with new[] (caller owns it) or NULL on failure.
	virtual void* Render(CSize fullTargetSize, CSize clippingSize, CPoint targetOffset, COLORREF background) const = 0;
};

// Creates vector image sources and renders them into the format used by CJPEGImage.
class CVectorReader {
public:
	// Opens and parses a vector file. Returns NULL if the file cannot be decoded.
	static CVectorImage* Open(LPCTSTR sFileName, EImageFormat eImageFormat);

	// Computes the fixed logical size of a vector image: keeps the aspect ratio and
	// only scales down when the image is larger than half of the screen size.
	static CSize GetInitialSize(const CVectorImage* pVector, CSize screenSize);

	// Renders the whole vector at the given logical size, e.g. for the initial
	// original-pixel buffer used for histograms and thumbnails.
	static void* RenderFull(const CVectorImage* pVector, CSize size, COLORREF background);
};
