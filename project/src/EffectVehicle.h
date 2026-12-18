#pragma once
#include "Effect.h"

namespace dae
{
	struct Material;

	//Adds everything Vehicle.fx needs on top of the shared world-view-projection and
	//diffuse map: the world matrix for bringing normals and tangents into world space,
	//the inverse view matrix for the camera position, and the remaining texture maps.
	class EffectVehicle final : public Effect
	{
	public:
		EffectVehicle(ID3D11Device* pDevice, const std::wstring& assetFile);

		void SetWorldMatrix(const Matrix& matrix);
		void SetViewInverseMatrix(const Matrix& matrix);

		//Binds the same textures the software pixel shader reads from
		void SetMaterial(const Material& material);

	private:
		ID3DX11EffectMatrixVariable* m_pMatWorldVariable{ nullptr };
		ID3DX11EffectMatrixVariable* m_pMatViewInverseVariable{ nullptr };

		ID3DX11EffectShaderResourceVariable* m_pNormalMapVariable{ nullptr };
		ID3DX11EffectShaderResourceVariable* m_pSpecularMapVariable{ nullptr };
		ID3DX11EffectShaderResourceVariable* m_pGlossMapVariable{ nullptr };
	};
}
