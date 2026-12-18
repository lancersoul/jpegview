#include "stdafx.h"
#include "VectorWrapper.h"

#include <math.h>
#include <new>
#include <stdint.h>
#include <vector>
#include <gdiplus.h>
#include <zlib.h>

#include "BasicProcessing.h"
#include "Helpers.h"
#include "MaxImageDef.h"

// NanoSVG uses a few C99 math functions that are not available under that name
// in older MSVC headers. Shim them only while the implementation is compiled.
#if defined(_MSC_VER)
static inline float NanoSVGRound(float fValue) {
	return (float)((fValue >= 0.0f) ? floor(fValue + 0.5f) : ceil(fValue - 0.5f));
}
static inline bool NanoSVGIsNaN(float fValue) {
	return fValue != fValue;
}
#pragma warning(push)
#pragma warning(disable: 4244) // conversion from float to int in NanoSVG
#pragma push_macro("roundf")
#pragma push_macro("isnan")
#undef roundf
#undef isnan
#define roundf(x) NanoSVGRound(x)
#define isnan(x) NanoSVGIsNaN(x)
#endif

#define NANOSVG_IMPLEMENTATION
#include "nanosvg/nanosvg.h"
#define NANOSVGRAST_IMPLEMENTATION
#include "nanosvg/nanosvgrast.h"

#if defined(_MSC_VER)
#undef roundf
#undef isnan
#pragma pop_macro("roundf")
#pragma pop_macro("isnan")
#pragma warning(pop)
#endif

namespace {

const size_t MAX_VECTOR_FILE_SIZE = 100 * 1024 * 1024;

static bool ReadFile(LPCTSTR sFileName, std::vector<char>& data) {
	FILE* pFile = _tfopen(sFileName, _T("rb"));
	if (pFile == NULL) {
		return false;
	}
	if (_fseeki64(pFile, 0, SEEK_END) != 0) {
		fclose(pFile);
		return false;
	}
	__int64 nFileSize = _ftelli64(pFile);
	if (nFileSize <= 0 || (unsigned __int64)nFileSize > MAX_VECTOR_FILE_SIZE ||
		_fseeki64(pFile, 0, SEEK_SET) != 0) {
		fclose(pFile);
		return false;
	}
	data.resize((size_t)nFileSize + 1);
	size_t nRead = fread(&data[0], 1, (size_t)nFileSize, pFile);
	fclose(pFile);
	if (nRead != (size_t)nFileSize) {
		return false;
	}
	data[nRead] = '\0'; // nsvgParse() expects a null terminated string
	return true;
}

// SVGZ is plain SVG compressed with gzip. zlib is already linked for PNG support.
static bool InflateGzip(const std::vector<char>& compressed, std::vector<char>& plain) {
	if (compressed.size() == 0 || compressed.size() > 0xFFFFFFFFULL) {
		return false;
	}

	z_stream stream = { 0 };
	if (inflateInit2(&stream, MAX_WBITS + 16) != Z_OK) {
		return false;
	}
	stream.next_in = reinterpret_cast<Bytef*>(const_cast<char*>(compressed.data()));
	stream.avail_in = (uInt)compressed.size();

	char buffer[16384];
	bool bSuccess = false;
	int nResult = Z_OK;
	while (nResult == Z_OK) {
		stream.next_out = reinterpret_cast<Bytef*>(buffer);
		stream.avail_out = sizeof(buffer);
		nResult = inflate(&stream, Z_NO_FLUSH);
		size_t nProduced = sizeof(buffer) - stream.avail_out;
		if (plain.size() + nProduced > MAX_VECTOR_FILE_SIZE) {
			break;
		}
		plain.insert(plain.end(), buffer, buffer + nProduced);
	}
	bSuccess = (nResult == Z_STREAM_END);
	inflateEnd(&stream);

	if (bSuccess) {
		plain.push_back('\0');
	}
	return bSuccess;
}

static CSize GetRasterSize(CSize sourceSize, const CProcessParams& processParams) {
	double dZoom = processParams.Zoom;
	CSize size = Helpers::GetVirtualImageSize(sourceSize,
		CSize(processParams.TargetWidth, processParams.TargetHeight), processParams.AutoZoomMode, dZoom);

	size.cx = max(1, size.cx);
	size.cy = max(1, size.cy);
	double dScale = min((double)MAX_IMAGE_DIMENSION / size.cx, (double)MAX_IMAGE_DIMENSION / size.cy);
	dScale = min(dScale, sqrt((double)MAX_IMAGE_PIXELS / ((double)size.cx * size.cy)));
	if (dScale < 1.0) {
		size.cx = max(1, (int)(size.cx * dScale));
		size.cy = max(1, (int)(size.cy * dScale));
	}
	return size;
}

static uint32 BlendOnBackground(const unsigned char* pPixel, uint32 nBackground) {
	int nAlpha = pPixel[3];
	if (nAlpha == 255) {
		return (uint32)(pPixel[0]) | ((uint32)pPixel[1] << 8) | ((uint32)pPixel[2] << 16) | 0xFF000000;
	}
	int nInvAlpha = 255 - nAlpha;
	int nRed = (pPixel[0] * nAlpha + (int)((nBackground >> 16) & 0xFF) * nInvAlpha + 127) / 255;
	int nGreen = (pPixel[1] * nAlpha + (int)((nBackground >> 8) & 0xFF) * nInvAlpha + 127) / 255;
	int nBlue = (pPixel[2] * nAlpha + (int)(nBackground & 0xFF) * nInvAlpha + 127) / 255;
	return (uint32)nRed | ((uint32)nGreen << 8) | ((uint32)nBlue << 16) | 0xFF000000;
}

static void* LoadSVG(const std::vector<char>& fileData, const CProcessParams& processParams,
	COLORREF background, int& nWidth, int& nHeight) {
	std::vector<char> svgData(fileData);
	if (svgData.size() >= 2 && (unsigned char)svgData[0] == 0x1F && (unsigned char)svgData[1] == 0x8B) {
		std::vector<char> plainData;
		if (!InflateGzip(svgData, plainData)) {
			return NULL;
		}
		svgData.swap(plainData);
	}

	// nsvgParse() modifies its input, so operate on a private copy.
	std::vector<char> parseData(svgData);
	parseData.push_back('\0');
	NSVGimage* pSVG = nsvgParse(&parseData[0], "px", 96.0f);
	if (pSVG == NULL || pSVG->shapes == NULL || pSVG->width <= 0.0f || pSVG->height <= 0.0f) {
		if (pSVG != NULL) {
			nsvgDelete(pSVG);
		}
		return NULL;
	}

	CSize sourceSize((int)(pSVG->width + 0.5f), (int)(pSVG->height + 0.5f));
	CSize size = GetRasterSize(sourceSize, processParams);
	size_t nPixels = (size_t)size.cx * size.cy;
	if (nPixels > ((size_t)-1) / 4) {
		nsvgDelete(pSVG);
		return NULL;
	}

	// NanoSVG writes RGBA top-down. Convert the buffer to BGRA in place,
	// using the configured transparency color as the background.
	unsigned char* pPixels = new(std::nothrow) unsigned char[nPixels * 4];
	if (pPixels == NULL) {
		nsvgDelete(pSVG);
		return NULL;
	}
	NSVGrasterizer* pRasterizer = nsvgCreateRasterizer();
	if (pRasterizer == NULL) {
		delete[] pPixels;
		nsvgDelete(pSVG);
		return NULL;
	}
	float fScale = (float)size.cx / pSVG->width;
	nsvgRasterize(pRasterizer, pSVG, 0.0f, 0.0f, fScale, pPixels, size.cx, size.cy, size.cx * 4);
	nsvgDeleteRasterizer(pRasterizer);
	nsvgDelete(pSVG);

	uint32 nBackground = (uint32)GetRValue(background) | ((uint32)GetGValue(background) << 8) |
		((uint32)GetBValue(background) << 16) | 0xFF000000;
	uint32* pDIB = reinterpret_cast<uint32*>(pPixels);
	for (size_t i = 0; i < nPixels; i++) {
		unsigned char pixel[4] = { pPixels[i * 4], pPixels[i * 4 + 1], pPixels[i * 4 + 2], pPixels[i * 4 + 3] };
		pDIB[i] = BlendOnBackground(pixel, nBackground);
	}

	nWidth = size.cx;
	nHeight = size.cy;
	return pDIB;
}

static void* LoadMetafile(LPCTSTR sFileName, const CProcessParams& processParams,
	COLORREF background, int& nWidth, int& nHeight) {
	Gdiplus::Metafile metafile(sFileName);
	if (metafile.GetLastStatus() != Gdiplus::Ok) {
		return NULL;
	}
	Gdiplus::MetafileHeader header;
	metafile.GetMetafileHeader(&header);
	CSize sourceSize(max(1, (int)header.Width), max(1, (int)header.Height));
	CSize size = GetRasterSize(sourceSize, processParams);

	Gdiplus::Bitmap bitmap(size.cx, size.cy, Gdiplus::PixelFormat32bppRGB);
	if (bitmap.GetLastStatus() != Gdiplus::Ok) {
		return NULL;
	}
	Gdiplus::Graphics graphics(&bitmap);
	if (graphics.GetLastStatus() != Gdiplus::Ok) {
		return NULL;
	}
	graphics.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
	Gdiplus::SolidBrush brush(Gdiplus::Color(255, GetRValue(background), GetGValue(background), GetBValue(background)));
	graphics.FillRectangle(&brush, 0, 0, size.cx, size.cy);
	graphics.DrawImage(&metafile, 0, 0, size.cx, size.cy);
	if (graphics.GetLastStatus() != Gdiplus::Ok) {
		return NULL;
	}

	Gdiplus::Rect rect(0, 0, size.cx, size.cy);
	Gdiplus::BitmapData data;
	if (bitmap.LockBits(&rect, Gdiplus::ImageLockModeRead, Gdiplus::PixelFormat32bppRGB, &data) != Gdiplus::Ok) {
		return NULL;
	}
	void* pDIB = CBasicProcessing::ConvertGdiplus32bppRGB(size.cx, size.cy, data.Stride, data.Scan0);
	bitmap.UnlockBits(&data);
	if (pDIB != NULL) {
		nWidth = size.cx;
		nHeight = size.cy;
	}
	return pDIB;
}

} // namespace

void* CVectorReader::Load(LPCTSTR sFileName, EImageFormat eImageFormat, const CProcessParams& processParams,
	COLORREF background, int& nWidth, int& nHeight) {
	if (eImageFormat == IF_SVG) {
		std::vector<char> fileData;
		if (!ReadFile(sFileName, fileData)) {
			return NULL;
		}
		return LoadSVG(fileData, processParams, background, nWidth, nHeight);
	} else if (eImageFormat == IF_METAFILE) {
		return LoadMetafile(sFileName, processParams, background, nWidth, nHeight);
	}
	return NULL;
}
