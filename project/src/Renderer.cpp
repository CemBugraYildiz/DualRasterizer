//External includes
#include "SDL.h"
#include "SDL_surface.h"

// Standard includes
#include <iostream>

//Project includes
#include "Renderer.h"
#include "ConsoleUtils.h"
#include "Effect.h"
#include "EffectVehicle.h"
#include "Mesh.h"
#include "Texture.h"
#include "Utils.h"

using namespace dae;

namespace
{
	//Both techniques use a different clear color so it is obvious which one is active,
	//unless the uniform clear color is toggled on (F10).
	constexpr ColorRGB HardwareClearColor{ 0.39f, 0.59f, 0.93f };
	constexpr ColorRGB SoftwareClearColor{ 0.39f, 0.39f, 0.39f };
	constexpr ColorRGB UniformClearColor{ 0.1f, 0.1f, 0.1f };

	constexpr float MeshRotationSpeed{ PI_DIV_4 }; //45 degrees per second

	//Everything a non-linear depth buffer holds for this scene sits between roughly
	//0.998 and 1.0, so the visualisation needs a tight remap to show anything.
	constexpr float DepthVisualizationMin{ 0.995f };

	//NDC bounds: [-1, 1] on x and y, [0, 1] on z
	bool IsOutsideFrustum(const Vector4& ndc)
	{
		return ndc.x < -1.f || ndc.x > 1.f
			|| ndc.y < -1.f || ndc.y > 1.f
			|| ndc.z < 0.f || ndc.z > 1.f;
	}
}

Renderer::Renderer(SDL_Window* pWindow) :
	m_pWindow(pWindow)
{
	//Initialize
	SDL_GetWindowSize(pWindow, &m_Width, &m_Height);

	//Shared camera, used by both the software and the hardware path
	m_Camera.Initialize({ 0.f, 0.f, -50.f }, 45.f,
		static_cast<float>(m_Width) / static_cast<float>(m_Height));

	//Software rasterizer buffers
	m_pFrontBuffer = SDL_GetWindowSurface(pWindow);
	m_pBackBuffer = SDL_CreateRGBSurface(0, m_Width, m_Height, 32, 0, 0, 0, 0);
	m_pBackBufferPixels = static_cast<uint32_t*>(m_pBackBuffer->pixels);
	m_pDepthBufferPixels = new float[static_cast<size_t>(m_Width) * m_Height];

	//Initialize DirectX pipeline
	const HRESULT result = InitializeDirectX();
	if (result == S_OK)
	{
		m_IsInitialized = true;
		std::cout << "DirectX is initialized and ready!\n";
	}
	else
	{
		std::cout << "DirectX initialization failed!\n";
		return;
	}

	InitializeScene();
}

Renderer::~Renderer()
{
	//Meshes own their effect, the renderer owns the textures
	for (Mesh* pMesh : m_Meshes)
		delete pMesh;

	for (Texture* pTexture : m_Textures)
		delete pTexture;

	delete[] m_pDepthBufferPixels;
	//m_pFrontBuffer is owned by the window, only the back buffer is ours
	if (m_pBackBuffer) SDL_FreeSurface(m_pBackBuffer);

	for (ID3D11RasterizerState* pState : m_pRasterizerStates)
	{
		if (pState) pState->Release();
	}

	if (m_pRenderTargetView) m_pRenderTargetView->Release();
	if (m_pRenderTargetBuffer) m_pRenderTargetBuffer->Release();
	if (m_pDepthStencilView) m_pDepthStencilView->Release();
	if (m_pDepthStencilBuffer) m_pDepthStencilBuffer->Release();
	if (m_pSwapChain) m_pSwapChain->Release();

	if (m_pDeviceContext)
	{
		m_pDeviceContext->ClearState();
		m_pDeviceContext->Flush();
		m_pDeviceContext->Release();
	}

	if (m_pDevice) m_pDevice->Release();
}

#pragma region Initialization
HRESULT Renderer::InitializeDirectX()
{
	//1. Create device and device context
	D3D_FEATURE_LEVEL featureLevel{ D3D_FEATURE_LEVEL_11_1 };
	uint32_t createDeviceFlags{ 0 };
#if defined(DEBUG) || defined(_DEBUG)
	createDeviceFlags |= D3D11_CREATE_DEVICE_DEBUG;
#endif

	HRESULT result = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, createDeviceFlags,
		&featureLevel, 1, D3D11_SDK_VERSION, &m_pDevice, nullptr, &m_pDeviceContext);

	if (FAILED(result) && (createDeviceFlags & D3D11_CREATE_DEVICE_DEBUG))
	{
		//The debug layer needs the "Graphics Tools" optional Windows feature. Without it
		//device creation fails outright, so fall back to a non-debug device.
		std::cout << "D3D11 debug layer unavailable, creating device without it.\n";
		createDeviceFlags &= ~D3D11_CREATE_DEVICE_DEBUG;
		result = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, createDeviceFlags,
			&featureLevel, 1, D3D11_SDK_VERSION, &m_pDevice, nullptr, &m_pDeviceContext);
	}

	if (FAILED(result))
		return result;

	//2. Create DXGI factory
	IDXGIFactory1* pDxgiFactory{ nullptr };
	result = CreateDXGIFactory1(__uuidof(IDXGIFactory1), reinterpret_cast<void**>(&pDxgiFactory));
	if (FAILED(result))
		return result;

	//3. Create swap chain
	DXGI_SWAP_CHAIN_DESC swapChainDesc{};
	swapChainDesc.BufferDesc.Width = m_Width;
	swapChainDesc.BufferDesc.Height = m_Height;
	swapChainDesc.BufferDesc.RefreshRate.Numerator = 1;
	swapChainDesc.BufferDesc.RefreshRate.Denominator = 60;
	swapChainDesc.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	swapChainDesc.BufferDesc.ScanlineOrdering = DXGI_MODE_SCANLINE_ORDER_UNSPECIFIED;
	swapChainDesc.BufferDesc.Scaling = DXGI_MODE_SCALING_UNSPECIFIED;
	swapChainDesc.SampleDesc.Count = 1;
	swapChainDesc.SampleDesc.Quality = 0;
	swapChainDesc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
	swapChainDesc.BufferCount = 1;
	swapChainDesc.Windowed = true;
	swapChainDesc.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
	swapChainDesc.Flags = 0;

	//Get the handle (HWND) from the SDL backbuffer
	SDL_SysWMinfo sysWMInfo{};
	SDL_GetVersion(&sysWMInfo.version);
	SDL_GetWindowWMInfo(m_pWindow, &sysWMInfo);
	swapChainDesc.OutputWindow = sysWMInfo.info.win.window;

	result = pDxgiFactory->CreateSwapChain(m_pDevice, &swapChainDesc, &m_pSwapChain);
	pDxgiFactory->Release();
	if (FAILED(result))
		return result;

	//4. Create depth stencil buffer and view
	D3D11_TEXTURE2D_DESC depthStencilDesc{};
	depthStencilDesc.Width = m_Width;
	depthStencilDesc.Height = m_Height;
	depthStencilDesc.MipLevels = 1;
	depthStencilDesc.ArraySize = 1;
	depthStencilDesc.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
	depthStencilDesc.SampleDesc.Count = 1;
	depthStencilDesc.SampleDesc.Quality = 0;
	depthStencilDesc.Usage = D3D11_USAGE_DEFAULT;
	depthStencilDesc.BindFlags = D3D11_BIND_DEPTH_STENCIL;
	depthStencilDesc.CPUAccessFlags = 0;
	depthStencilDesc.MiscFlags = 0;

	D3D11_DEPTH_STENCIL_VIEW_DESC depthStencilViewDesc{};
	depthStencilViewDesc.Format = depthStencilDesc.Format;
	depthStencilViewDesc.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
	depthStencilViewDesc.Texture2D.MipSlice = 0;

	result = m_pDevice->CreateTexture2D(&depthStencilDesc, nullptr, &m_pDepthStencilBuffer);
	if (FAILED(result))
		return result;

	result = m_pDevice->CreateDepthStencilView(m_pDepthStencilBuffer, &depthStencilViewDesc, &m_pDepthStencilView);
	if (FAILED(result))
		return result;

	//5. Create render target view on the back buffer
	result = m_pSwapChain->GetBuffer(0, __uuidof(ID3D11Texture2D), reinterpret_cast<void**>(&m_pRenderTargetBuffer));
	if (FAILED(result))
		return result;

	result = m_pDevice->CreateRenderTargetView(m_pRenderTargetBuffer, nullptr, &m_pRenderTargetView);
	if (FAILED(result))
		return result;

	//6. Bind the views to the output merger stage
	m_pDeviceContext->OMSetRenderTargets(1, &m_pRenderTargetView, m_pDepthStencilView);

	//7. Set the viewport
	D3D11_VIEWPORT viewport{};
	viewport.Width = static_cast<float>(m_Width);
	viewport.Height = static_cast<float>(m_Height);
	viewport.TopLeftX = 0.f;
	viewport.TopLeftY = 0.f;
	viewport.MinDepth = 0.f;
	viewport.MaxDepth = 1.f;
	m_pDeviceContext->RSSetViewports(1, &viewport);

	//8. Create the rasterizer state for every cull mode, so F9 is a state swap
	return CreateRasterizerStates();
}

HRESULT Renderer::CreateRasterizerStates()
{
	D3D11_RASTERIZER_DESC desc{};
	desc.FillMode = D3D11_FILL_SOLID;
	//Front faces are clockwise in screen space, which is the same convention
	//Utils::IsCulled uses on the software side.
	desc.FrontCounterClockwise = false;
	desc.DepthBias = 0;
	desc.DepthBiasClamp = 0.f;
	desc.SlopeScaledDepthBias = 0.f;
	desc.DepthClipEnable = true;
	desc.ScissorEnable = false;
	desc.MultisampleEnable = false;
	desc.AntialiasedLineEnable = false;

	constexpr D3D11_CULL_MODE cullModes[3]
	{
		D3D11_CULL_BACK,  //CullMode::BackFace
		D3D11_CULL_FRONT, //CullMode::FrontFace
		D3D11_CULL_NONE   //CullMode::None
	};

	for (int i{}; i < 3; ++i)
	{
		desc.CullMode = cullModes[i];

		const HRESULT result = m_pDevice->CreateRasterizerState(&desc, &m_pRasterizerStates[i]);
		if (FAILED(result))
			return result;
	}

	return S_OK;
}

ID3D11RasterizerState* Renderer::GetRasterizerState(CullMode cullMode) const
{
	return m_pRasterizerStates[static_cast<int>(cullMode)];
}

Texture* Renderer::LoadTexture(const std::string& path)
{
	Texture* pTexture = Texture::LoadFromFile(path, m_pDevice);
	if (pTexture)
		m_Textures.push_back(pTexture);

	return pTexture;
}

void Renderer::InitializeScene()
{
	//--------- Vehicle, opaque ---------
	m_pVehicleEffect = new EffectVehicle{ m_pDevice, L"resources/Vehicle.fx" };
	m_pVehicleMesh = new Mesh{ m_pDevice, "resources/vehicle.obj", m_pVehicleEffect };
	m_Meshes.push_back(m_pVehicleMesh);

	//Loaded once and handed to both the effect and the software material
	Material& vehicleMaterial = m_pVehicleMesh->GetMaterial();
	vehicleMaterial.pDiffuse = LoadTexture("resources/vehicle_diffuse.png");
	vehicleMaterial.pNormal = LoadTexture("resources/vehicle_normal.png");
	vehicleMaterial.pSpecular = LoadTexture("resources/vehicle_specular.png");
	vehicleMaterial.pGloss = LoadTexture("resources/vehicle_gloss.png");
	vehicleMaterial.shininess = Shading::Shininess;
	m_pVehicleEffect->SetMaterial(vehicleMaterial);

	if (!m_pVehicleMesh->IsValid())
		std::cout << "Scene: vehicle mesh could not be created.\n";

	//--------- FireFX, transparent ---------
	Effect* pFireEffect = new Effect{ m_pDevice, L"resources/Fire.fx" };
	m_pFireMesh = new Mesh{ m_pDevice, "resources/fireFX.obj", pFireEffect };
	m_Meshes.push_back(m_pFireMesh);

	Material& fireMaterial = m_pFireMesh->GetMaterial();
	fireMaterial.pDiffuse = LoadTexture("resources/fireFX_diffuse.png");
	fireMaterial.useTransparency = true;
	pFireEffect->SetDiffuseMap(fireMaterial.pDiffuse);

	if (!m_pFireMesh->IsValid())
		std::cout << "Scene: fire mesh could not be created.\n";

	//Push the starting sampling state into every effect
	for (Mesh* pMesh : m_Meshes)
		pMesh->GetEffect()->SetSamplerType(m_SamplerType);
}
#pragma endregion

void Renderer::Update(const Timer* pTimer)
{
	m_Camera.Update(pTimer);

	if (m_IsRotating)
		m_MeshRotationAngle += MeshRotationSpeed * pTimer->GetElapsed();

	//Rebuilt from the accumulated angle rather than multiplied in place, which keeps
	//the transform free of the drift a per frame matrix multiplication introduces.
	const Matrix world{ Matrix::CreateRotationY(m_MeshRotationAngle) * Matrix::CreateTranslation(m_MeshPosition) };
	for (Mesh* pMesh : m_Meshes)
		pMesh->SetWorldMatrix(world);
}

ColorRGB Renderer::GetClearColor() const
{
	if (m_UseUniformClearColor)
		return UniformClearColor;

	return (m_RenderTechnique == RenderTechnique::Hardware) ? HardwareClearColor : SoftwareClearColor;
}

void Renderer::Render() const
{
	if (!m_IsInitialized)
		return;

	//The scene, camera, meshes and materials above this point are shared. Only the
	//rasterization itself, and how the result reaches the window, differ.
	if (m_RenderTechnique == RenderTechnique::Hardware)
		RenderHardware();
	else
		RenderSoftware();
}

void Renderer::RenderHardware() const
{
	const ColorRGB clearColor{ GetClearColor() };
	const float color[4]{ clearColor.r, clearColor.g, clearColor.b, 1.f };

	m_pDeviceContext->ClearRenderTargetView(m_pRenderTargetView, color);
	m_pDeviceContext->ClearDepthStencilView(m_pDepthStencilView, D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1.f, 0);

	const Matrix viewProjection{ m_Camera.GetViewMatrix() * m_Camera.GetProjectionMatrix() };

	//Opaque geometry first, the transparent fire blends on top of it
	if (m_pVehicleMesh && m_pVehicleMesh->IsValid())
	{
		m_pVehicleEffect->SetWorldViewProjectionMatrix(m_pVehicleMesh->GetWorldMatrix() * viewProjection);
		m_pVehicleEffect->SetWorldMatrix(m_pVehicleMesh->GetWorldMatrix());
		m_pVehicleEffect->SetViewInverseMatrix(m_Camera.GetInverseViewMatrix());

		m_pDeviceContext->RSSetState(GetRasterizerState(m_CullMode));
		m_pVehicleMesh->RenderHardware(m_pDeviceContext);
	}

	if (m_ShowFireMesh && m_pFireMesh && m_pFireMesh->IsValid())
	{
		m_pFireMesh->GetEffect()->SetWorldViewProjectionMatrix(m_pFireMesh->GetWorldMatrix() * viewProjection);

		//A pair of crossed quads, so it is always drawn double sided regardless of F9
		m_pDeviceContext->RSSetState(GetRasterizerState(CullMode::None));
		m_pFireMesh->RenderHardware(m_pDeviceContext);
	}

	m_pSwapChain->Present(0, 0);
}

#pragma region Software rasterizer
Vector2 Renderer::NdcToScreen(const Vector4& ndc) const
{
	return {
		(ndc.x + 1.f) * 0.5f * static_cast<float>(m_Width),
		(1.f - ndc.y) * 0.5f * static_cast<float>(m_Height)
	};
}

ColorRGB Renderer::ReadBackBuffer(int pixelIndex) const
{
	uint8_t r{}, g{}, b{};
	SDL_GetRGB(m_pBackBufferPixels[pixelIndex], m_pBackBuffer->format, &r, &g, &b);

	return { r / 255.f, g / 255.f, b / 255.f };
}

void Renderer::WriteBackBuffer(int pixelIndex, const ColorRGB& color) const
{
	//Clamped per channel, which is what DirectX does when writing to a UNORM render
	//target. Scaling the color down instead would shift its hue and break parity.
	m_pBackBufferPixels[pixelIndex] = SDL_MapRGB(m_pBackBuffer->format,
		static_cast<uint8_t>(Saturate(color.r) * 255.f),
		static_cast<uint8_t>(Saturate(color.g) * 255.f),
		static_cast<uint8_t>(Saturate(color.b) * 255.f));
}

void Renderer::TransformVertices(Mesh& mesh, const Matrix& viewProjection) const
{
	const Matrix& world{ mesh.GetWorldMatrix() };
	const Matrix worldViewProjection{ world * viewProjection };

	const std::vector<Vertex_In>& verticesIn{ mesh.GetVertices() };
	std::vector<Vertex_Out>& verticesOut{ mesh.GetVerticesOut() };

	for (size_t i{}; i < verticesIn.size(); ++i)
	{
		const Vertex_In& in{ verticesIn[i] };
		Vertex_Out& out{ verticesOut[i] };

		out.position = worldViewProjection.TransformPoint({ in.position, 1.f });

		//Perspective divide. w is deliberately left untouched: it is the view space
		//depth and drives the perspective correct interpolation further down.
		if (out.position.w != 0.f)
		{
			const float invW{ 1.f / out.position.w };
			out.position.x *= invW;
			out.position.y *= invW;
			out.position.z *= invW;
		}

		out.uv = in.uv;
		out.normal = world.TransformVector(in.normal).Normalized();
		out.tangent = world.TransformVector(in.tangent).Normalized();
		out.viewDirection = (world.TransformPoint(in.position) - m_Camera.GetOrigin()).Normalized();
	}
}

void Renderer::RasterizeMesh(const Mesh& mesh, CullMode cullMode) const
{
	const std::vector<Vertex_Out>& vertices{ mesh.GetVerticesOut() };
	const std::vector<uint32_t>& indices{ mesh.GetIndices() };
	const Material& material{ mesh.GetMaterial() };

	//Transparent geometry never writes depth, so it contributes nothing to visualise
	if (m_VisualizeDepthBuffer && material.useTransparency)
		return;

	for (size_t i{}; i + 2 < indices.size(); i += 3)
	{
		const Vertex_Out& v0{ vertices[indices[i]] };
		const Vertex_Out& v1{ vertices[indices[i + 1]] };
		const Vertex_Out& v2{ vertices[indices[i + 2]] };

		//Early NDC culling: x and y in [-1, 1], z in [0, 1]. A negative w means the
		//vertex sits behind the camera, where the divide above flipped its signs.
		if (v0.position.w <= 0.f || v1.position.w <= 0.f || v2.position.w <= 0.f)
			continue;

		if (IsOutsideFrustum(v0.position) || IsOutsideFrustum(v1.position) || IsOutsideFrustum(v2.position))
			continue;

		const Vector2 s0{ NdcToScreen(v0.position) };
		const Vector2 s1{ NdcToScreen(v1.position) };
		const Vector2 s2{ NdcToScreen(v2.position) };

		//Triangle culling, from the same m_CullMode the hardware rasterizer state uses
		const float signedArea{ Utils::SignedArea(s0, s1, s2) };
		if (Utils::IsCulled(signedArea, cullMode))
			continue;

		//Screen space bounding box, clamped to the screen
		const int minX{ std::max(0, static_cast<int>(std::floor(std::min(s0.x, std::min(s1.x, s2.x))))) };
		const int maxX{ std::min(m_Width - 1, static_cast<int>(std::ceil(std::max(s0.x, std::max(s1.x, s2.x))))) };
		const int minY{ std::max(0, static_cast<int>(std::floor(std::min(s0.y, std::min(s1.y, s2.y))))) };
		const int maxY{ std::min(m_Height - 1, static_cast<int>(std::ceil(std::max(s0.y, std::max(s1.y, s2.y))))) };

		if (m_VisualizeBoundingBox)
		{
			for (int py{ minY }; py <= maxY; ++py)
			{
				for (int px{ minX }; px <= maxX; ++px)
					WriteBackBuffer(px + py * m_Width, colors::White);
			}
			continue;
		}

		for (int py{ minY }; py <= maxY; ++py)
		{
			for (int px{ minX }; px <= maxX; ++px)
			{
				const Vector2 pixel{ static_cast<float>(px) + 0.5f, static_cast<float>(py) + 0.5f };

				Vector3 weights{};
				if (!Utils::HitTest_Triangle(pixel, s0, s1, s2, signedArea, weights))
					continue;

				const int pixelIndex{ px + py * m_Width };

				//NDC depth is linear in screen space after the perspective divide, so it
				//interpolates with the plain barycentric weights - exactly like DirectX.
				const float depth{
					v0.position.z * weights.x +
					v1.position.z * weights.y +
					v2.position.z * weights.z
				};

				//DepthFunc = less
				if (depth >= m_pDepthBufferPixels[pixelIndex])
					continue;

				if (m_VisualizeDepthBuffer)
				{
					m_pDepthBufferPixels[pixelIndex] = depth;

					//The usable range of a non-linear depth buffer sits very close to 1,
					//so it is remapped to get any visible contrast at all.
					const float remapped{ (Clamp(depth, DepthVisualizationMin, 1.f) - DepthVisualizationMin)
						/ (1.f - DepthVisualizationMin) };
					WriteBackBuffer(pixelIndex, ColorRGB{ remapped, remapped, remapped });
					continue;
				}

				//Every attribute other than depth needs the perspective correct form
				const float interpolatedW{ 1.f / (
					weights.x / v0.position.w +
					weights.y / v1.position.w +
					weights.z / v2.position.w) };

				Vertex_Out pixelVertex{};
				pixelVertex.uv = (
					v0.uv / v0.position.w * weights.x +
					v1.uv / v1.position.w * weights.y +
					v2.uv / v2.position.w * weights.z) * interpolatedW;

				ColorRGB finalColor{};

				if (material.useTransparency)
				{
					//Same blend as Fire.fx: src_alpha / inv_src_alpha, and no depth write
					float alpha{};
					const ColorRGB source{ material.pDiffuse->Sample(pixelVertex.uv, alpha) };

					finalColor = source * alpha + ReadBackBuffer(pixelIndex) * (1.f - alpha);
				}
				else
				{
					pixelVertex.normal = ((
						v0.normal / v0.position.w * weights.x +
						v1.normal / v1.position.w * weights.y +
						v2.normal / v2.position.w * weights.z) * interpolatedW).Normalized();

					pixelVertex.tangent = ((
						v0.tangent / v0.position.w * weights.x +
						v1.tangent / v1.position.w * weights.y +
						v2.tangent / v2.position.w * weights.z) * interpolatedW).Normalized();

					pixelVertex.viewDirection = ((
						v0.viewDirection / v0.position.w * weights.x +
						v1.viewDirection / v1.position.w * weights.y +
						v2.viewDirection / v2.position.w * weights.z) * interpolatedW).Normalized();

					finalColor = PixelShading(pixelVertex, material);

					//DepthWriteMask = all for opaque geometry only
					m_pDepthBufferPixels[pixelIndex] = depth;
				}

				WriteBackBuffer(pixelIndex, finalColor);
			}
		}
	}
}

ColorRGB Renderer::PixelShading(const Vertex_Out& vertex, const Material& material) const
{
	Vector3 normal{ vertex.normal };

	if (m_UseNormalMap && material.pNormal)
	{
		const Vector3 binormal{ Vector3::Cross(vertex.normal, vertex.tangent) };
		const Matrix tangentSpaceAxis{ vertex.tangent, binormal, vertex.normal, Vector3::Zero };

		const ColorRGB sampled{ material.pNormal->Sample(vertex.uv) };
		const Vector3 sampledNormal{ 2.f * sampled.r - 1.f, 2.f * sampled.g - 1.f, 2.f * sampled.b - 1.f };

		normal = tangentSpaceAxis.TransformVector(sampledNormal.Normalized()).Normalized();
	}

	const float observedArea{ Vector3::Dot(normal, -Shading::LightDirection) };
	if (observedArea <= 0.f)
		return colors::Black;

	const ColorRGB diffuse{ BRDF::Lambert(Shading::DiffuseReflectance, material.pDiffuse->Sample(vertex.uv)) };

	const float exponent{ material.pGloss->Sample(vertex.uv).r * material.shininess };
	const ColorRGB specular{ BRDF::Phong(material.pSpecular->Sample(vertex.uv), exponent,
		Shading::LightDirection, vertex.viewDirection, normal) };

	switch (m_ShadingMode)
	{
	case ShadingMode::ObservedArea:
		return { observedArea, observedArea, observedArea };
	case ShadingMode::Diffuse:
		return Shading::LightColor * diffuse * observedArea;
	case ShadingMode::Specular:
		return specular * observedArea;
	case ShadingMode::Combined:
	default:
		return (Shading::LightColor * diffuse + Shading::Ambient + specular) * observedArea;
	}
}

void Renderer::RenderSoftware() const
{
	SDL_LockSurface(m_pBackBuffer);

	const ColorRGB clearColor{ GetClearColor() };
	SDL_FillRect(m_pBackBuffer, nullptr, SDL_MapRGB(m_pBackBuffer->format,
		static_cast<uint8_t>(clearColor.r * 255.f),
		static_cast<uint8_t>(clearColor.g * 255.f),
		static_cast<uint8_t>(clearColor.b * 255.f)));

	std::fill_n(m_pDepthBufferPixels, static_cast<size_t>(m_Width) * m_Height, FLT_MAX);

	const Matrix viewProjection{ m_Camera.GetViewMatrix() * m_Camera.GetProjectionMatrix() };

	//Opaque geometry first, the transparent fire blends on top of it
	if (m_pVehicleMesh && m_pVehicleMesh->IsValid())
	{
		TransformVertices(*m_pVehicleMesh, viewProjection);
		RasterizeMesh(*m_pVehicleMesh, m_CullMode);
	}

	//F3 hides the fire in both techniques, so flipping with F1 keeps the same image
	if (m_ShowFireMesh && m_pFireMesh && m_pFireMesh->IsValid())
	{
		TransformVertices(*m_pFireMesh, viewProjection);
		RasterizeMesh(*m_pFireMesh, CullMode::None);
	}

	SDL_UnlockSurface(m_pBackBuffer);
	SDL_BlitSurface(m_pBackBuffer, nullptr, m_pFrontBuffer, nullptr);
	SDL_UpdateWindowSurface(m_pWindow);
}
#pragma endregion

#pragma region Toggles
namespace
{
	const char* ToString(CullMode cullMode)
	{
		switch (cullMode)
		{
		case CullMode::BackFace:  return "BACK";
		case CullMode::FrontFace: return "FRONT";
		case CullMode::None:      return "NONE";
		}
		return "UNKNOWN";
	}

	const char* ToString(SamplerType samplerType)
	{
		switch (samplerType)
		{
		case SamplerType::Point:       return "POINT";
		case SamplerType::Linear:      return "LINEAR";
		case SamplerType::Anisotropic: return "ANISOTROPIC";
		}
		return "UNKNOWN";
	}

	const char* ToString(ShadingMode shadingMode)
	{
		switch (shadingMode)
		{
		case ShadingMode::Combined:     return "COMBINED";
		case ShadingMode::ObservedArea: return "OBSERVED_AREA";
		case ShadingMode::Diffuse:      return "DIFFUSE";
		case ShadingMode::Specular:     return "SPECULAR";
		}
		return "UNKNOWN";
	}

	const char* OnOff(bool value) { return value ? "ON" : "OFF"; }

	//Colours a single message in the same colour its key binding group uses, and puts
	//the console back to default afterwards.
	struct ScopedConsoleColor final
	{
		explicit ScopedConsoleColor(ConsoleColor color) { SetConsoleColor(color); }
		~ScopedConsoleColor() { SetConsoleColor(ConsoleColor::Default); }

		ScopedConsoleColor(const ScopedConsoleColor&) = delete;
		ScopedConsoleColor& operator=(const ScopedConsoleColor&) = delete;
	};
}

void Renderer::ToggleRenderTechnique()
{
	m_RenderTechnique = (m_RenderTechnique == RenderTechnique::Hardware)
		? RenderTechnique::Software
		: RenderTechnique::Hardware;

	const ScopedConsoleColor color{ ConsoleColor::Shared };
	std::cout << "**(SHARED) Rasterizer Mode = "
		<< (m_RenderTechnique == RenderTechnique::Hardware ? "HARDWARE" : "SOFTWARE") << '\n';
}

void Renderer::ToggleRotation()
{
	m_IsRotating = !m_IsRotating;

	const ScopedConsoleColor color{ ConsoleColor::Shared };
	std::cout << "**(SHARED) Vehicle Rotation " << OnOff(m_IsRotating) << '\n';
}

void Renderer::CycleCullMode()
{
	m_CullMode = static_cast<CullMode>((static_cast<int>(m_CullMode) + 1) % 3);

	const ScopedConsoleColor color{ ConsoleColor::Shared };
	std::cout << "**(SHARED) CullMode = " << ToString(m_CullMode) << '\n';
}

void Renderer::ToggleUniformClearColor()
{
	m_UseUniformClearColor = !m_UseUniformClearColor;

	const ScopedConsoleColor color{ ConsoleColor::Shared };
	std::cout << "**(SHARED) Uniform ClearColor " << OnOff(m_UseUniformClearColor) << '\n';
}

void Renderer::ToggleFireMesh()
{
	m_ShowFireMesh = !m_ShowFireMesh;

	const ScopedConsoleColor color{ ConsoleColor::Hardware };
	std::cout << "**(HARDWARE) FireFX " << OnOff(m_ShowFireMesh) << '\n';
}

void Renderer::CycleSamplerType()
{
	m_SamplerType = static_cast<SamplerType>((static_cast<int>(m_SamplerType) + 1) % 3);

	//Each sampling state is its own technique, so the effects need to know which to use
	for (Mesh* pMesh : m_Meshes)
		pMesh->GetEffect()->SetSamplerType(m_SamplerType);

	const ScopedConsoleColor color{ ConsoleColor::Hardware };
	std::cout << "**(HARDWARE) Sampler State = " << ToString(m_SamplerType) << '\n';
}

void Renderer::CycleShadingMode()
{
	m_ShadingMode = static_cast<ShadingMode>((static_cast<int>(m_ShadingMode) + 1) % 4);

	const ScopedConsoleColor color{ ConsoleColor::Software };
	std::cout << "**(SOFTWARE) Shading Mode = " << ToString(m_ShadingMode) << '\n';
}

void Renderer::ToggleNormalMap()
{
	m_UseNormalMap = !m_UseNormalMap;

	const ScopedConsoleColor color{ ConsoleColor::Software };
	std::cout << "**(SOFTWARE) NormalMap " << OnOff(m_UseNormalMap) << '\n';
}

void Renderer::ToggleDepthBufferVisualization()
{
	m_VisualizeDepthBuffer = !m_VisualizeDepthBuffer;

	const ScopedConsoleColor color{ ConsoleColor::Software };
	std::cout << "**(SOFTWARE) DepthBuffer Visualization " << OnOff(m_VisualizeDepthBuffer) << '\n';
}

void Renderer::ToggleBoundingBoxVisualization()
{
	m_VisualizeBoundingBox = !m_VisualizeBoundingBox;

	const ScopedConsoleColor color{ ConsoleColor::Software };
	std::cout << "**(SOFTWARE) BoundingBox Visualization " << OnOff(m_VisualizeBoundingBox) << '\n';
}
#pragma endregion
