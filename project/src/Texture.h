#pragma once
#include <cstdint>
#include <string>
#include "ColorRGB.h"

struct SDL_Surface;
struct ID3D11Device;
struct ID3D11Texture2D;
struct ID3D11ShaderResourceView;

namespace dae
{
	struct Vector2;

	//One texture, two consumers: the SDL surface feeds the software pixel shader,
	//the shader resource view feeds the DirectX pipeline. Loaded once, used by both.
	class Texture final
	{
	public:
		~Texture();

		Texture(const Texture&) = delete;
		Texture(Texture&&) noexcept = delete;
		Texture& operator=(const Texture&) = delete;
		Texture& operator=(Texture&&) noexcept = delete;

		//Returns nullptr when the file could not be opened. Passing a device is optional:
		//without one only the software side of the texture is created.
		static Texture* LoadFromFile(const std::string& path, ID3D11Device* pDevice = nullptr);

		ColorRGB Sample(const Vector2& uv) const;
		ColorRGB Sample(const Vector2& uv, float& alpha) const;

		ID3D11ShaderResourceView* GetShaderResourceView() const { return m_pShaderResourceView; }

	private:
		explicit Texture(SDL_Surface* pSurface);

		bool CreateDirectXResources(ID3D11Device* pDevice);

		SDL_Surface* m_pSurface{ nullptr };
		uint32_t* m_pSurfacePixels{ nullptr };

		ID3D11Texture2D* m_pResource{ nullptr };
		ID3D11ShaderResourceView* m_pShaderResourceView{ nullptr };
	};
}
