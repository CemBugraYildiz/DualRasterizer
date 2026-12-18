#include "Texture.h"

#include <cmath>
#include <iostream>

#include <SDL_surface.h>
#include <SDL_image.h>
#include <d3d11.h>

#include "Vector2.h"

namespace dae
{
	Texture::Texture(SDL_Surface* pSurface) :
		m_pSurface{ pSurface },
		m_pSurfacePixels{ static_cast<uint32_t*>(pSurface->pixels) }
	{
	}

	Texture::~Texture()
	{
		if (m_pShaderResourceView) m_pShaderResourceView->Release();
		if (m_pResource) m_pResource->Release();

		if (m_pSurface)
		{
			SDL_FreeSurface(m_pSurface);
			m_pSurface = nullptr;
		}
	}

	Texture* Texture::LoadFromFile(const std::string& path, ID3D11Device* pDevice)
	{
		SDL_Surface* pLoaded = IMG_Load(path.c_str());
		if (!pLoaded)
		{
			std::cout << "Texture::LoadFromFile failed for '" << path << "': " << IMG_GetError() << '\n';
			return nullptr;
		}

		//Force a single known layout: RGBA, one byte per channel. That keeps SDL_GetRGBA
		//cheap on the software side and lets DirectX upload the pixels without conversion.
		SDL_Surface* pConverted = SDL_ConvertSurfaceFormat(pLoaded, SDL_PIXELFORMAT_RGBA32, 0);
		SDL_FreeSurface(pLoaded);

		if (!pConverted)
		{
			std::cout << "Texture::LoadFromFile could not convert '" << path << "': " << SDL_GetError() << '\n';
			return nullptr;
		}

		Texture* pTexture = new Texture{ pConverted };

		if (pDevice && !pTexture->CreateDirectXResources(pDevice))
		{
			std::cout << "Texture::LoadFromFile could not create DirectX resources for '" << path << "'\n";
		}

		return pTexture;
	}

	bool Texture::CreateDirectXResources(ID3D11Device* pDevice)
	{
		D3D11_TEXTURE2D_DESC desc{};
		desc.Width = static_cast<UINT>(m_pSurface->w);
		desc.Height = static_cast<UINT>(m_pSurface->h);
		desc.MipLevels = 1;
		desc.ArraySize = 1;
		desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
		desc.SampleDesc.Count = 1;
		desc.SampleDesc.Quality = 0;
		desc.Usage = D3D11_USAGE_DEFAULT;
		desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
		desc.CPUAccessFlags = 0;
		desc.MiscFlags = 0;

		D3D11_SUBRESOURCE_DATA initData{};
		initData.pSysMem = m_pSurface->pixels;
		initData.SysMemPitch = static_cast<UINT>(m_pSurface->pitch);
		initData.SysMemSlicePitch = static_cast<UINT>(m_pSurface->h * m_pSurface->pitch);

		HRESULT result = pDevice->CreateTexture2D(&desc, &initData, &m_pResource);
		if (FAILED(result))
			return false;

		D3D11_SHADER_RESOURCE_VIEW_DESC srvDesc{};
		srvDesc.Format = desc.Format;
		srvDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
		srvDesc.Texture2D.MostDetailedMip = 0;
		srvDesc.Texture2D.MipLevels = 1;

		result = pDevice->CreateShaderResourceView(m_pResource, &srvDesc, &m_pShaderResourceView);
		return SUCCEEDED(result);
	}

	ColorRGB Texture::Sample(const Vector2& uv) const
	{
		float alpha{};
		return Sample(uv, alpha);
	}

	ColorRGB Texture::Sample(const Vector2& uv, float& alpha) const
	{
		//Wrap, matching the D3D11_TEXTURE_ADDRESS_WRAP the hardware samplers use.
		const float u{ uv.x - std::floor(uv.x) };
		const float v{ uv.y - std::floor(uv.y) };

		const int x{ std::min(static_cast<int>(u * m_pSurface->w), m_pSurface->w - 1) };
		const int y{ std::min(static_cast<int>(v * m_pSurface->h), m_pSurface->h - 1) };

		const uint32_t pixel{ m_pSurfacePixels[x + y * m_pSurface->w] };

		uint8_t r{}, g{}, b{}, a{};
		SDL_GetRGBA(pixel, m_pSurface->format, &r, &g, &b, &a);

		alpha = static_cast<float>(a) / 255.f;

		return {
			static_cast<float>(r) / 255.f,
			static_cast<float>(g) / 255.f,
			static_cast<float>(b) / 255.f
		};
	}
}
