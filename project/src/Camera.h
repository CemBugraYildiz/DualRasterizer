#pragma once
#include "Math.h"

namespace dae
{
	class Timer;

	//Shared by both render paths. It owns a View and a Projection matrix, which the
	//software rasterizer multiplies on the CPU and the effects upload as gWorldViewProj.
	//Note: the plane members are called NearPlane/FarPlane on purpose - <windows.h>
	//defines 'near' and 'far' as macros, so those names cannot be used here.
	class Camera final
	{
	public:
		Camera() = default;

		void Initialize(const Vector3& origin, float fovAngle, float aspectRatio,
			float nearPlane = 0.1f, float farPlane = 100.f);

		void Update(const Timer* pTimer);
		void SetAspectRatio(float aspectRatio);

		const Matrix& GetViewMatrix() const { return m_ViewMatrix; }
		const Matrix& GetInverseViewMatrix() const { return m_InvViewMatrix; }
		const Matrix& GetProjectionMatrix() const { return m_ProjectionMatrix; }

		const Vector3& GetOrigin() const { return m_Origin; }

	private:
		void CalculateViewMatrix();
		void CalculateProjectionMatrix();

		Vector3 m_Origin{};

		float m_FovAngle{ 45.f };
		float m_Fov{ 1.f };            //tan(fovAngle / 2), the form the projection matrix needs
		float m_AspectRatio{ 1.f };
		float m_NearPlane{ 0.1f };
		float m_FarPlane{ 100.f };

		Vector3 m_Forward{ Vector3::UnitZ };
		Vector3 m_Up{ Vector3::UnitY };
		Vector3 m_Right{ Vector3::UnitX };

		float m_TotalPitch{};
		float m_TotalYaw{};

		Matrix m_ViewMatrix{};
		Matrix m_InvViewMatrix{};
		Matrix m_ProjectionMatrix{};

		static constexpr float m_MoveSpeed{ 15.f };        //units per second
		static constexpr float m_BoostFactor{ 4.f };       //LSHIFT
		static constexpr float m_MouseMoveSpeed{ 0.15f };  //units per pixel
		static constexpr float m_MouseRotateSpeed{ 0.4f }; //degrees per pixel
		static constexpr float m_MaxPitch{ 89.f };         //degrees, keeps the camera from flipping
	};
}
