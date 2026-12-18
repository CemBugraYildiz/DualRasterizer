#include "EffectVehicle.h"

#include "Texture.h"

namespace dae
{
	EffectVehicle::EffectVehicle(ID3D11Device* pDevice, const std::wstring& assetFile) :
		Effect{ pDevice, assetFile }
	{
		if (!m_pEffect)
			return;

		m_pMatWorldVariable = GetVariable("gWorldMatrix")->AsMatrix();
		m_pMatViewInverseVariable = GetVariable("gViewInverse")->AsMatrix();

		m_pNormalMapVariable = GetVariable("gNormalMap")->AsShaderResource();
		m_pSpecularMapVariable = GetVariable("gSpecularMap")->AsShaderResource();
		m_pGlossMapVariable = GetVariable("gGlossMap")->AsShaderResource();
	}

	void EffectVehicle::SetWorldMatrix(const Matrix& matrix)
	{
		if (m_pMatWorldVariable && m_pMatWorldVariable->IsValid())
			m_pMatWorldVariable->SetMatrix(reinterpret_cast<const float*>(&matrix));
	}

	void EffectVehicle::SetViewInverseMatrix(const Matrix& matrix)
	{
		if (m_pMatViewInverseVariable && m_pMatViewInverseVariable->IsValid())
			m_pMatViewInverseVariable->SetMatrix(reinterpret_cast<const float*>(&matrix));
	}

	void EffectVehicle::SetMaterial(const Material& material)
	{
		SetDiffuseMap(material.pDiffuse);

		if (material.pNormal && m_pNormalMapVariable && m_pNormalMapVariable->IsValid())
			m_pNormalMapVariable->SetResource(material.pNormal->GetShaderResourceView());

		if (material.pSpecular && m_pSpecularMapVariable && m_pSpecularMapVariable->IsValid())
			m_pSpecularMapVariable->SetResource(material.pSpecular->GetShaderResourceView());

		if (material.pGloss && m_pGlossMapVariable && m_pGlossMapVariable->IsValid())
			m_pGlossMapVariable->SetResource(material.pGloss->GetShaderResourceView());
	}
}
