#pragma once
#include <string>

#include <d3d11.h>
#include <d3dx11effect.h>

#include "Math.h"
#include "DataTypes.h"

namespace dae
{
	class Texture;

	//Wraps one compiled .fx file. Every shader exposes three techniques that differ only
	//in their texture sampling state, which is what F4 cycles through. Derived effects
	//add whatever extra variables their shader declares.
	class Effect
	{
	public:
		Effect(ID3D11Device* pDevice, const std::wstring& assetFile);
		virtual ~Effect();

		Effect(const Effect&) = delete;
		Effect(Effect&&) noexcept = delete;
		Effect& operator=(const Effect&) = delete;
		Effect& operator=(Effect&&) noexcept = delete;

		bool IsValid() const;

		ID3DX11Effect* GetEffect() const { return m_pEffect; }
		ID3DX11EffectTechnique* GetTechnique() const;

		void SetSamplerType(SamplerType samplerType) { m_SamplerType = samplerType; }

		void SetWorldViewProjectionMatrix(const Matrix& matrix);
		void SetDiffuseMap(const Texture* pTexture);

	protected:
		//Returns nullptr and logs the shader compiler output when the file fails to compile.
		static ID3DX11Effect* LoadEffect(ID3D11Device* pDevice, const std::wstring& assetFile);

		//Both log when the name is missing from the shader, which otherwise fails silently.
		ID3DX11EffectVariable* GetVariable(const std::string& name) const;
		ID3DX11EffectTechnique* GetTechniqueByName(const std::string& name) const;

		ID3DX11Effect* m_pEffect{ nullptr };

		//Indexed by SamplerType
		ID3DX11EffectTechnique* m_pTechniques[3]{};
		SamplerType m_SamplerType{ SamplerType::Point };

		ID3DX11EffectMatrixVariable* m_pMatWorldViewProjVariable{ nullptr };
		ID3DX11EffectShaderResourceVariable* m_pDiffuseMapVariable{ nullptr };
	};
}
