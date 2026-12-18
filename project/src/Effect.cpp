#include "Effect.h"

#include <iostream>
#include <sstream>

#include <d3dcompiler.h>

#include "Texture.h"

namespace dae
{
	Effect::Effect(ID3D11Device* pDevice, const std::wstring& assetFile)
	{
		m_pEffect = LoadEffect(pDevice, assetFile);
		if (!m_pEffect)
			return;

		m_pTechniques[static_cast<int>(SamplerType::Point)] = GetTechniqueByName("PointTechnique");
		m_pTechniques[static_cast<int>(SamplerType::Linear)] = GetTechniqueByName("LinearTechnique");
		m_pTechniques[static_cast<int>(SamplerType::Anisotropic)] = GetTechniqueByName("AnisotropicTechnique");

		m_pMatWorldViewProjVariable = GetVariable("gWorldViewProj")->AsMatrix();
		m_pDiffuseMapVariable = GetVariable("gDiffuseMap")->AsShaderResource();
	}

	Effect::~Effect()
	{
		//Technique and variable interfaces are owned by the effect, so only the effect is released.
		if (m_pEffect) m_pEffect->Release();
	}

	bool Effect::IsValid() const
	{
		for (ID3DX11EffectTechnique* pTechnique : m_pTechniques)
		{
			if (!pTechnique || !pTechnique->IsValid())
				return false;
		}

		return true;
	}

	ID3DX11EffectTechnique* Effect::GetTechnique() const
	{
		return m_pTechniques[static_cast<int>(m_SamplerType)];
	}

	ID3DX11Effect* Effect::LoadEffect(ID3D11Device* pDevice, const std::wstring& assetFile)
	{
		ID3D10Blob* pErrorBlob{ nullptr };
		ID3DX11Effect* pEffect{ nullptr };

		DWORD shaderFlags{ 0 };
#if defined(DEBUG) || defined(_DEBUG)
		shaderFlags |= D3DCOMPILE_DEBUG;
		shaderFlags |= D3DCOMPILE_SKIP_OPTIMIZATION;
#endif

		const HRESULT result = D3DX11CompileEffectFromFile(assetFile.c_str(), nullptr, nullptr,
			shaderFlags, 0, pDevice, &pEffect, &pErrorBlob);

		if (FAILED(result))
		{
			if (pErrorBlob)
			{
				const char* pErrors = static_cast<char*>(pErrorBlob->GetBufferPointer());

				std::wstringstream ss;
				for (unsigned int i = 0; i < pErrorBlob->GetBufferSize(); ++i)
					ss << pErrors[i];

				pErrorBlob->Release();
				std::wcout << ss.str() << L'\n';
			}
			else
			{
				std::wcout << L"EffectLoader: failed to create effect from file '" << assetFile << L"'\n";
			}

			return nullptr;
		}

		if (pErrorBlob) pErrorBlob->Release();
		return pEffect;
	}

	ID3DX11EffectVariable* Effect::GetVariable(const std::string& name) const
	{
		ID3DX11EffectVariable* pVariable = m_pEffect->GetVariableByName(name.c_str());
		if (!pVariable->IsValid())
			std::cout << "Effect: shader variable '" << name << "' not found\n";

		return pVariable;
	}

	ID3DX11EffectTechnique* Effect::GetTechniqueByName(const std::string& name) const
	{
		ID3DX11EffectTechnique* pTechnique = m_pEffect->GetTechniqueByName(name.c_str());
		if (!pTechnique->IsValid())
			std::cout << "Effect: technique '" << name << "' not found\n";

		return pTechnique;
	}

	void Effect::SetWorldViewProjectionMatrix(const Matrix& matrix)
	{
		if (m_pMatWorldViewProjVariable && m_pMatWorldViewProjVariable->IsValid())
			m_pMatWorldViewProjVariable->SetMatrix(reinterpret_cast<const float*>(&matrix));
	}

	void Effect::SetDiffuseMap(const Texture* pTexture)
	{
		if (pTexture && m_pDiffuseMapVariable && m_pDiffuseMapVariable->IsValid())
			m_pDiffuseMapVariable->SetResource(pTexture->GetShaderResourceView());
	}
}
