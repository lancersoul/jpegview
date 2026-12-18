#include "stdafx.h"
#include "VectorWrapper.h"

#include <math.h>
#include <new>
#include <stdint.h>
#include <vector>
#include <gdiplus.h>
#include <zlib.h>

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
// Upper bound for a single rendered buffer (64M pixels = 256 MB). Normal
// viewport-sized renders are far below this, it only guards against bogus sizes.
const size_t MAX_VECTOR_RENDER_PIXELS = 64 * 1024 * 1024;

static bool IsValidDimension(double dValue) {
	return dValue == dValue && dValue > 0.0 && dValue < 1.0e9;
}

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
	int nResult = Z_OK;
	try {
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
	} catch (...) {
		inflateEnd(&stream);
		throw;
	}
	bool bSuccess = (nResult == Z_STREAM_END);
	inflateEnd(&stream);

	if (bSuccess) {
		plain.push_back('\0');
	}
	return bSuccess;
}

static unsigned char* AllocRenderBuffer(CSize fullTargetSize, CSize clippingSize, size_t& nPixels) {
	if (fullTargetSize.cx <= 0 || fullTargetSize.cy <= 0 ||
		fullTargetSize.cx > (int)MAX_IMAGE_DIMENSION || fullTargetSize.cy > (int)MAX_IMAGE_DIMENSION ||
		clippingSize.cx <= 0 || clippingSize.cy <= 0 ||
		clippingSize.cx > (int)MAX_IMAGE_DIMENSION || clippingSize.cy > (int)MAX_IMAGE_DIMENSION) {
		return NULL;
	}
	nPixels = (size_t)clippingSize.cx * (size_t)clippingSize.cy;
	if (nPixels > MAX_VECTOR_RENDER_PIXELS || nPixels > ((size_t)-1) / 4) {
		return NULL;
	}
	return new(std::nothrow) unsigned char[nPixels * 4];
}

// NanoSVG returns non-premultiplied RGBA pixels. Internal JPEGView pixels are
// 32 bpp BGRA (0xAARRGGBB), so blend on the background and reorder the channels.
static uint32 BlendOnBackground(const unsigned char* pPixel, BYTE bgRed, BYTE bgGreen, BYTE bgBlue) {
	int nAlpha = pPixel[3];
	if (nAlpha == 255) {
		return (uint32)pPixel[2] | ((uint32)pPixel[1] << 8) | ((uint32)pPixel[0] << 16) | 0xFF000000u;
	}
	int nInvAlpha = 255 - nAlpha;
	int nRed = (pPixel[0] * nAlpha + bgRed * nInvAlpha + 127) / 255;
	int nGreen = (pPixel[1] * nAlpha + bgGreen * nInvAlpha + 127) / 255;
	int nBlue = (pPixel[2] * nAlpha + bgBlue * nInvAlpha + 127) / 255;
	return (uint32)nBlue | ((uint32)nGreen << 8) | ((uint32)nRed << 16) | 0xFF000000u;
}

static void ConvertRGBAToDIBInPlace(unsigned char* pPixels, size_t nPixels, COLORREF background) {
	BYTE bgRed = GetRValue(background);
	BYTE bgGreen = GetGValue(background);
	BYTE bgBlue = GetBValue(background);
	uint32* pDIB = reinterpret_cast<uint32*>(pPixels);
	for (size_t i = 0; i < nPixels; i++) {
		unsigned char pixel[4] = { pPixels[i * 4], pPixels[i * 4 + 1], pPixels[i * 4 + 2], pPixels[i * 4 + 3] };
		pDIB[i] = BlendOnBackground(pixel, bgRed, bgGreen, bgBlue);
	}
}

class CSvgVectorImage : public CVectorImage {
public:
	explicit CSvgVectorImage(NSVGimage* pSVG) : m_pSVG(pSVG) {}
	~CSvgVectorImage() override {
		if (m_pSVG != NULL) {
			nsvgDelete(m_pSVG);
			m_pSVG = NULL;
		}
	}

	void GetIntrinsicSize(double& dWidth, double& dHeight) const override {
		dWidth = m_pSVG->width;
		dHeight = m_pSVG->height;
	}

	void* Render(CSize fullTargetSize, CSize clippingSize, CPoint targetOffset, COLORREF background) const override {
		size_t nPixels = 0;
		unsigned char* pPixels = AllocRenderBuffer(fullTargetSize, clippingSize, nPixels);
		if (pPixels == NULL) {
			return NULL;
		}
		NSVGrasterizer* pRasterizer = nsvgCreateRasterizer();
		if (pRasterizer == NULL) {
			delete[] pPixels;
			return NULL;
		}
		float fScale = (float)min((double)fullTargetSize.cx / m_pSVG->width,
			(double)fullTargetSize.cy / m_pSVG->height);
		nsvgRasterize(pRasterizer, m_pSVG, -(float)targetOffset.x, -(float)targetOffset.y, fScale,
			pPixels, clippingSize.cx, clippingSize.cy, clippingSize.cx * 4);
		nsvgDeleteRasterizer(pRasterizer);

		ConvertRGBAToDIBInPlace(pPixels, nPixels, background);
		return pPixels;
	}

private:
	NSVGimage* m_pSVG;
};

class CMetafileVectorImage : public CVectorImage {
public:
	CMetafileVectorImage(Gdiplus::Metafile* pMetafile, double dWidth, double dHeight) :
		m_pMetafile(pMetafile), m_dWidth(dWidth), m_dHeight(dHeight) {}
	~CMetafileVectorImage() override {
		delete m_pMetafile;
		m_pMetafile = NULL;
	}

	void GetIntrinsicSize(double& dWidth, double& dHeight) const override {
		dWidth = m_dWidth;
		dHeight = m_dHeight;
	}

	void* Render(CSize fullTargetSize, CSize clippingSize, CPoint targetOffset, COLORREF background) const override {
		size_t nPixels = 0;
		unsigned char* pPixels = AllocRenderBuffer(fullTargetSize, clippingSize, nPixels);
		if (pPixels == NULL) {
			return NULL;
		}

		bool bOk = false;
		{
			Gdiplus::Bitmap bitmap(clippingSize.cx, clippingSize.cy, clippingSize.cx * 4,
				Gdiplus::PixelFormat32bppRGB, pPixels);
			if (bitmap.GetLastStatus() == Gdiplus::Ok) {
				Gdiplus::Graphics graphics(&bitmap);
				if (graphics.GetLastStatus() == Gdiplus::Ok) {
					graphics.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
					graphics.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);
					Gdiplus::SolidBrush brush(Gdiplus::Color(255, GetRValue(background),
						GetGValue(background), GetBValue(background)));
					graphics.FillRectangle(&brush, 0, 0, clippingSize.cx, clippingSize.cy);
					graphics.TranslateTransform(-(Gdiplus::REAL)targetOffset.x, -(Gdiplus::REAL)targetOffset.y);
					graphics.DrawImage(m_pMetafile, 0, 0, fullTargetSize.cx, fullTargetSize.cy);
					bOk = graphics.GetLastStatus() == Gdiplus::Ok;
				}
			}
		}
		if (!bOk) {
			delete[] pPixels;
			return NULL;
		}

		uint32* pDIB = reinterpret_cast<uint32*>(pPixels);
		for (size_t i = 0; i < nPixels; i++) {
			pDIB[i] |= 0xFF000000u;
		}
		return pDIB;
	}

private:
	Gdiplus::Metafile* m_pMetafile;
	double m_dWidth;
	double m_dHeight;
};

} // namespace

CVectorImage* CVectorReader::Open(LPCTSTR sFileName, EImageFormat eImageFormat) {
	if (eImageFormat == IF_SVG) {
		try {
			std::vector<char> fileData;
			if (!ReadFile(sFileName, fileData)) {
				return NULL;
			}
			if (fileData.size() >= 2 && (unsigned char)fileData[0] == 0x1F && (unsigned char)fileData[1] == 0x8B) {
				std::vector<char> plainData;
				if (!InflateGzip(fileData, plainData)) {
					return NULL;
				}
				fileData.swap(plainData);
			}

			// nsvgParse() modifies its input, fileData is already null terminated.
			NSVGimage* pSVG = nsvgParse(&fileData[0], "px", 96.0f);
			if (pSVG == NULL) {
				return NULL;
			}
			if (pSVG->shapes == NULL || !IsValidDimension(pSVG->width) || !IsValidDimension(pSVG->height)) {
				nsvgDelete(pSVG);
				return NULL;
			}
			CSvgVectorImage* pImage = new(std::nothrow) CSvgVectorImage(pSVG);
			if (pImage == NULL) {
				nsvgDelete(pSVG);
			}
			return pImage;
		} catch (...) {
			return NULL;
		}
	} else if (eImageFormat == IF_METAFILE) {
		try {
			Gdiplus::Metafile* pMetafile = new(std::nothrow) Gdiplus::Metafile(sFileName, FALSE);
			if (pMetafile == NULL) {
				return NULL;
			}
			if (pMetafile->GetLastStatus() != Gdiplus::Ok) {
				delete pMetafile;
				return NULL;
			}
			Gdiplus::MetafileHeader header;
			pMetafile->GetMetafileHeader(&header);
			double dWidth = header.Width > 0 ? (double)header.Width : 1.0;
			double dHeight = header.Height > 0 ? (double)header.Height : 1.0;
			if (!IsValidDimension(dWidth)) dWidth = 1.0;
			if (!IsValidDimension(dHeight)) dHeight = 1.0;

			CMetafileVectorImage* pImage = new(std::nothrow) CMetafileVectorImage(pMetafile, dWidth, dHeight);
			if (pImage == NULL) {
				delete pMetafile;
			}
			return pImage;
		} catch (...) {
			return NULL;
		}
	}
	return NULL;
}

CSize CVectorReader::GetInitialSize(const CVectorImage* pVector, CSize screenSize) {
	if (pVector == NULL) {
		return CSize(1, 1);
	}
	double dWidth = 1.0, dHeight = 1.0;
	pVector->GetIntrinsicSize(dWidth, dHeight);
	if (!IsValidDimension(dWidth) || !IsValidDimension(dHeight)) {
		dWidth = 1.0;
		dHeight = 1.0;
	}

	// Fixed initial state: downscale only, so that the logical image does not
	// exceed half of the screen width and half of the screen height.
	double dMaxWidth = (double)max(1, screenSize.cx) * 0.5;
	double dMaxHeight = (double)max(1, screenSize.cy) * 0.5;
	double dScale = min(1.0, min(dMaxWidth / dWidth, dMaxHeight / dHeight));
	dWidth *= dScale;
	dHeight *= dScale;

	// Keep the logical size within what CJPEGImage and the render budget support.
	double dLimitScale = min(1.0, min((double)MAX_IMAGE_DIMENSION / dWidth, (double)MAX_IMAGE_DIMENSION / dHeight));
	if (dLimitScale < 1.0) {
		dWidth *= dLimitScale;
		dHeight *= dLimitScale;
	}
	if (dWidth * dHeight > (double)MAX_VECTOR_RENDER_PIXELS) {
		double dPixelScale = sqrt((double)MAX_VECTOR_RENDER_PIXELS / (dWidth * dHeight));
		dWidth *= dPixelScale;
		dHeight *= dPixelScale;
	}

	int nWidth = max(1, min((int)MAX_IMAGE_DIMENSION, (int)dWidth));
	int nHeight = max(1, min((int)MAX_IMAGE_DIMENSION, (int)dHeight));
	return CSize(nWidth, nHeight);
}

void* CVectorReader::RenderFull(const CVectorImage* pVector, CSize size, COLORREF background) {
	if (pVector == NULL) {
		return NULL;
	}
	return pVector->Render(size, size, CPoint(0, 0), background);
}
