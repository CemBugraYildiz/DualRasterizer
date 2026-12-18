#pragma once
#include <vector>

// SDL Headers
#include "SDL.h"
#include "SDL_syswm.h"
#include "SDL_surface.h"
#include "SDL_image.h"

// DirectX Headers
#include <dxgi.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <d3dx11effect.h>

// Framework Headers
#include "Timer.h"
#include "Camera.h"
#include "DataTypes.h"

namespace dae
{
	class Mesh;
	class Texture;
	class EffectVehicle;

	//A single renderer drives both techniques. Everything that is technique independent
	//- camera, meshes, textures, cull mode, rotation - lives here once and is shared.
	//Only the steps that genuinely differ branch on m_RenderTechnique.
	class Renderer final
	{
	public:
		Renderer(SDL_Window* pWindow);
		~Renderer();

		Renderer(const Renderer&) = delete;
		Renderer(Renderer&&) noexcept = delete;
		Renderer& operator=(const Renderer&) = delete;
		Renderer& operator=(Renderer&&) noexcept = delete;

		void Update(const Timer* pTimer);
		void Render() const;

		//--------- Shared toggles ---------
		void ToggleRenderTechnique();  //F1
		void ToggleRotation();         //F2
		void CycleCullMode();          //F9
		void ToggleUniformClearColor();//F10

		//--------- Hardware only ---------
		void ToggleFireMesh();         //F3
		void CycleSamplerType();       //F4

		//--------- Software only ---------
		void CycleShadingMode();       //F5
		void ToggleNormalMap();        //F6
		void ToggleDepthBufferVisualization(); //F7
		void ToggleBoundingBoxVisualization(); //F8

	private:
		enum class RenderTechnique
		{
			Hardware,
			Software
		};

		HRESULT InitializeDirectX();
		HRESULT CreateRasterizerStates();
		void InitializeScene();

		void RenderHardware() const;
		ID3D11RasterizerState* GetRasterizerState(CullMode cullMode) const;

		//--------- Software rasterizer ---------
		void RenderSoftware() const;

		//Vertex stage: object space to NDC, keeping the clip space w for perspective
		//correct interpolation. Writes into the mesh its own vertices_out.
		void TransformVertices(Mesh& mesh, const Matrix& viewProjection) const;
		void RasterizeMesh(const Mesh& mesh, CullMode cullMode) const;

		//Mirrors the Shade() function in resources/Vehicle.fx
		ColorRGB PixelShading(const Vertex_Out& vertex, const Material& material) const;

		Vector2 NdcToScreen(const Vector4& ndc) const;
		ColorRGB ReadBackBuffer(int pixelIndex) const;
		void WriteBackBuffer(int pixelIndex, const ColorRGB& color) const;

		//Loads a texture and keeps ownership of it, so a texture used by several
		//materials or effects is only ever loaded once.
		Texture* LoadTexture(const std::string& path);

		ColorRGB GetClearColor() const;

		SDL_Window* m_pWindow{};

		int m_Width{};
		int m_Height{};

		bool m_IsInitialized{ false };

		Camera m_Camera{};

		//--------- Scene ---------
		std::vector<Mesh*> m_Meshes{};
		std::vector<Texture*> m_Textures{};

		//Non-owning, the meshes live in m_Meshes and own their effect
		Mesh* m_pVehicleMesh{ nullptr };
		Mesh* m_pFireMesh{ nullptr };
		EffectVehicle* m_pVehicleEffect{ nullptr };

		Vector3 m_MeshPosition{ 0.f, 0.f, 0.f };
		float m_MeshRotationAngle{};

		//--------- Shared state ---------
		RenderTechnique m_RenderTechnique{ RenderTechnique::Hardware };
		CullMode m_CullMode{ CullMode::BackFace };
		bool m_IsRotating{ true };
		bool m_UseUniformClearColor{ false };

		//--------- Hardware state ---------
		bool m_ShowFireMesh{ true };
		SamplerType m_SamplerType{ SamplerType::Point };

		//--------- Software state ---------
		ShadingMode m_ShadingMode{ ShadingMode::Combined };
		bool m_UseNormalMap{ true };
		bool m_VisualizeDepthBuffer{ false };
		bool m_VisualizeBoundingBox{ false };

		//--------- DirectX ---------
		ID3D11Device* m_pDevice{ nullptr };
		ID3D11DeviceContext* m_pDeviceContext{ nullptr };
		IDXGISwapChain* m_pSwapChain{ nullptr };
		ID3D11Texture2D* m_pDepthStencilBuffer{ nullptr };
		ID3D11DepthStencilView* m_pDepthStencilView{ nullptr };
		ID3D11Resource* m_pRenderTargetBuffer{ nullptr };
		ID3D11RenderTargetView* m_pRenderTargetView{ nullptr };

		//Indexed by CullMode. Shared concept with the software rasterizer, which reads
		//the same m_CullMode through Utils::IsCulled.
		ID3D11RasterizerState* m_pRasterizerStates[3]{};

		//--------- Software rasterizer ---------
		SDL_Surface* m_pFrontBuffer{ nullptr };
		SDL_Surface* m_pBackBuffer{ nullptr };
		uint32_t* m_pBackBufferPixels{ nullptr };
		float* m_pDepthBufferPixels{ nullptr };
	};
}
