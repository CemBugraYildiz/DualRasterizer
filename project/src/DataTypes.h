#pragma once
#include "Math.h"

namespace dae
{
	class Texture;

	//Vertex as it lives in the vertex buffer. The layout of this struct is mirrored
	//by the DirectX input layout, so both render paths consume the exact same data.
	struct Vertex_In
	{
		Vector3 position{};
		Vector2 uv{};
		Vector3 normal{};
		Vector3 tangent{};
	};

	//Result of the software vertex stage. Position is in screen space,
	//with the original clip-space w kept around for perspective correct interpolation.
	struct Vertex_Out
	{
		Vector4 position{};
		Vector2 uv{};
		Vector3 normal{};
		Vector3 tangent{};
		Vector3 viewDirection{};
	};

	//Shared by both render paths: the software rasterizer reads the sign of the
	//triangle area, the hardware rasterizer maps these onto D3D11_CULL_MODE.
	enum class CullMode
	{
		BackFace,
		FrontFace,
		None
	};

	//Software only (F5)
	enum class ShadingMode
	{
		Combined,
		ObservedArea,
		Diffuse,
		Specular
	};

	//Hardware only (F4)
	enum class SamplerType
	{
		Point,
		Linear,
		Anisotropic
	};

	struct DirectionalLight
	{
		Vector3 direction{};
		ColorRGB color{ colors::White };
		float intensity{ 1.f };
	};

	//The one description of the scene lighting. Both render paths must produce the same
	//image, so these values are mirrored literally in resources/Vehicle.fx - change them
	//in both places or the two techniques drift apart.
	namespace Shading
	{
		inline const Vector3 LightDirection{ .577f, -.577f, .577f };
		inline const ColorRGB LightColor{ 1.f, 1.f, 1.f };
		inline const ColorRGB Ambient{ 0.03f, 0.03f, 0.03f };

		constexpr float DiffuseReflectance{ 7.f };
		constexpr float Shininess{ 25.f };
	}

	//Texture set used by the software pixel shader. The very same Texture objects
	//are handed to the effects, so nothing is loaded twice.
	struct Material
	{
		Texture* pDiffuse{ nullptr };
		Texture* pNormal{ nullptr };
		Texture* pSpecular{ nullptr };
		Texture* pGloss{ nullptr };

		float shininess{ 25.f };
		bool useTransparency{ false };
	};
}
