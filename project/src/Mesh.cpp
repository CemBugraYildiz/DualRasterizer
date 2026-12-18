#include "Mesh.h"

#include <cstddef>
#include <iostream>

#include "Effect.h"
#include "Utils.h"

namespace dae
{
	Mesh::Mesh(ID3D11Device* pDevice, const std::string& objPath, Effect* pEffect) :
		m_pEffect{ pEffect }
	{
		if (!Utils::ParseOBJ(objPath, m_Vertices, m_Indices))
		{
			std::cout << "Mesh: could not parse '" << objPath << "'\n";
			return;
		}

		m_VerticesOut.resize(m_Vertices.size());
		m_NumIndices = static_cast<uint32_t>(m_Indices.size());

		if (!m_pEffect || !m_pEffect->IsValid())
		{
			std::cout << "Mesh: '" << objPath << "' was given an invalid effect\n";
			return;
		}

		m_IsValid = CreateBuffers(pDevice);
	}

	Mesh::~Mesh()
	{
		if (m_pIndexBuffer) m_pIndexBuffer->Release();
		if (m_pVertexBuffer) m_pVertexBuffer->Release();
		if (m_pInputLayout) m_pInputLayout->Release();

		delete m_pEffect;
	}

	bool Mesh::CreateBuffers(ID3D11Device* pDevice)
	{
		//The layout mirrors Vertex_In field for field, so both paths read identical data.
		static constexpr uint32_t numElements{ 4 };
		D3D11_INPUT_ELEMENT_DESC vertexDesc[numElements]{};

		vertexDesc[0].SemanticName = "POSITION";
		vertexDesc[0].Format = DXGI_FORMAT_R32G32B32_FLOAT;
		vertexDesc[0].AlignedByteOffset = static_cast<UINT>(offsetof(Vertex_In, position));
		vertexDesc[0].InputSlotClass = D3D11_INPUT_PER_VERTEX_DATA;

		vertexDesc[1].SemanticName = "TEXCOORD";
		vertexDesc[1].Format = DXGI_FORMAT_R32G32_FLOAT;
		vertexDesc[1].AlignedByteOffset = static_cast<UINT>(offsetof(Vertex_In, uv));
		vertexDesc[1].InputSlotClass = D3D11_INPUT_PER_VERTEX_DATA;

		vertexDesc[2].SemanticName = "NORMAL";
		vertexDesc[2].Format = DXGI_FORMAT_R32G32B32_FLOAT;
		vertexDesc[2].AlignedByteOffset = static_cast<UINT>(offsetof(Vertex_In, normal));
		vertexDesc[2].InputSlotClass = D3D11_INPUT_PER_VERTEX_DATA;

		vertexDesc[3].SemanticName = "TANGENT";
		vertexDesc[3].Format = DXGI_FORMAT_R32G32B32_FLOAT;
		vertexDesc[3].AlignedByteOffset = static_cast<UINT>(offsetof(Vertex_In, tangent));
		vertexDesc[3].InputSlotClass = D3D11_INPUT_PER_VERTEX_DATA;

		//Create the input layout against the signature of the first pass
		D3DX11_PASS_DESC passDesc{};
		HRESULT result = m_pEffect->GetTechnique()->GetPassByIndex(0)->GetDesc(&passDesc);
		if (FAILED(result))
			return false;

		result = pDevice->CreateInputLayout(vertexDesc, numElements,
			passDesc.pIAInputSignature, passDesc.IAInputSignatureSize, &m_pInputLayout);
		if (FAILED(result))
			return false;

		//Vertex buffer
		D3D11_BUFFER_DESC bufferDesc{};
		bufferDesc.Usage = D3D11_USAGE_IMMUTABLE;
		bufferDesc.ByteWidth = static_cast<uint32_t>(sizeof(Vertex_In) * m_Vertices.size());
		bufferDesc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
		bufferDesc.CPUAccessFlags = 0;
		bufferDesc.MiscFlags = 0;

		D3D11_SUBRESOURCE_DATA initData{};
		initData.pSysMem = m_Vertices.data();

		result = pDevice->CreateBuffer(&bufferDesc, &initData, &m_pVertexBuffer);
		if (FAILED(result))
			return false;

		//Index buffer
		bufferDesc.Usage = D3D11_USAGE_IMMUTABLE;
		bufferDesc.ByteWidth = static_cast<uint32_t>(sizeof(uint32_t) * m_Indices.size());
		bufferDesc.BindFlags = D3D11_BIND_INDEX_BUFFER;
		bufferDesc.CPUAccessFlags = 0;
		bufferDesc.MiscFlags = 0;

		initData.pSysMem = m_Indices.data();

		result = pDevice->CreateBuffer(&bufferDesc, &initData, &m_pIndexBuffer);
		return SUCCEEDED(result);
	}

	void Mesh::RenderHardware(ID3D11DeviceContext* pDeviceContext) const
	{
		if (!m_IsValid)
			return;

		//1. Set primitive topology
		pDeviceContext->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

		//2. Set input layout
		pDeviceContext->IASetInputLayout(m_pInputLayout);

		//3. Set vertex buffer
		constexpr UINT stride = sizeof(Vertex_In);
		constexpr UINT offset = 0;
		pDeviceContext->IASetVertexBuffers(0, 1, &m_pVertexBuffer, &stride, &offset);

		//4. Set index buffer
		pDeviceContext->IASetIndexBuffer(m_pIndexBuffer, DXGI_FORMAT_R32_UINT, 0);

		//5. Draw
		D3DX11_TECHNIQUE_DESC techDesc{};
		m_pEffect->GetTechnique()->GetDesc(&techDesc);
		for (UINT p = 0; p < techDesc.Passes; ++p)
		{
			m_pEffect->GetTechnique()->GetPassByIndex(p)->Apply(0, pDeviceContext);
			pDeviceContext->DrawIndexed(m_NumIndices, 0, 0);
		}
	}
}
