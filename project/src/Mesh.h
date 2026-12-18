#pragma once
#include <string>
#include <vector>

#include <d3d11.h>

#include "DataTypes.h"

namespace dae
{
	class Effect;

	//One mesh, two render paths. The CPU side vertex/index data feeds the software
	//rasterizer, the GPU buffers built from that exact same data feed DirectX.
	class Mesh final
	{
	public:
		Mesh(ID3D11Device* pDevice, const std::string& objPath, Effect* pEffect);
		~Mesh();

		Mesh(const Mesh&) = delete;
		Mesh(Mesh&&) noexcept = delete;
		Mesh& operator=(const Mesh&) = delete;
		Mesh& operator=(Mesh&&) noexcept = delete;

		bool IsValid() const { return m_IsValid; }

		void RenderHardware(ID3D11DeviceContext* pDeviceContext) const;

		const std::vector<Vertex_In>& GetVertices() const { return m_Vertices; }
		const std::vector<uint32_t>& GetIndices() const { return m_Indices; }
		std::vector<Vertex_Out>& GetVerticesOut() { return m_VerticesOut; }
		const std::vector<Vertex_Out>& GetVerticesOut() const { return m_VerticesOut; }

		const Matrix& GetWorldMatrix() const { return m_WorldMatrix; }
		void SetWorldMatrix(const Matrix& matrix) { m_WorldMatrix = matrix; }

		Effect* GetEffect() const { return m_pEffect; }

		Material& GetMaterial() { return m_Material; }
		const Material& GetMaterial() const { return m_Material; }

	private:
		bool CreateBuffers(ID3D11Device* pDevice);

		std::vector<Vertex_In> m_Vertices{};
		std::vector<uint32_t> m_Indices{};
		std::vector<Vertex_Out> m_VerticesOut{};

		Matrix m_WorldMatrix{};
		Material m_Material{};

		//The mesh owns its effect
		Effect* m_pEffect{ nullptr };

		ID3D11InputLayout* m_pInputLayout{ nullptr };
		ID3D11Buffer* m_pVertexBuffer{ nullptr };
		ID3D11Buffer* m_pIndexBuffer{ nullptr };
		uint32_t m_NumIndices{};

		bool m_IsValid{ false };
	};
}
