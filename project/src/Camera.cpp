#include "Camera.h"

#include <SDL_keyboard.h>
#include <SDL_mouse.h>

#include "Timer.h"

namespace dae
{
	void Camera::Initialize(const Vector3& origin, float fovAngle, float aspectRatio,
		float nearPlane, float farPlane)
	{
		m_Origin = origin;
		m_FovAngle = fovAngle;
		m_Fov = tanf((fovAngle * TO_RADIANS) / 2.f);
		m_AspectRatio = aspectRatio;
		m_NearPlane = nearPlane;
		m_FarPlane = farPlane;

		CalculateViewMatrix();
		CalculateProjectionMatrix();
	}

	void Camera::SetAspectRatio(float aspectRatio)
	{
		if (AreEqual(m_AspectRatio, aspectRatio))
			return;

		m_AspectRatio = aspectRatio;
		CalculateProjectionMatrix();
	}

	void Camera::CalculateViewMatrix()
	{
		const Matrix rotation{ Matrix::CreateRotation(m_TotalPitch * TO_RADIANS, m_TotalYaw * TO_RADIANS, 0.f) };

		m_Forward = rotation.TransformVector(Vector3::UnitZ).Normalized();
		m_Right = Vector3::Cross(Vector3::UnitY, m_Forward).Normalized();
		m_Up = Vector3::Cross(m_Forward, m_Right).Normalized();

		m_InvViewMatrix = Matrix{ m_Right, m_Up, m_Forward, m_Origin };
		m_ViewMatrix = Matrix::Inverse(m_InvViewMatrix);
	}

	void Camera::CalculateProjectionMatrix()
	{
		m_ProjectionMatrix = Matrix::CreatePerspectiveFovLH(m_Fov, m_AspectRatio, m_NearPlane, m_FarPlane);
	}

	void Camera::Update(const Timer* pTimer)
	{
		const float deltaTime{ pTimer->GetElapsed() };

		const uint8_t* pKeyboardState = SDL_GetKeyboardState(nullptr);

		int mouseX{}, mouseY{};
		const uint32_t mouseState = SDL_GetRelativeMouseState(&mouseX, &mouseY);
		const bool leftMouse{ (mouseState & SDL_BUTTON(SDL_BUTTON_LEFT)) != 0 };
		const bool rightMouse{ (mouseState & SDL_BUTTON(SDL_BUTTON_RIGHT)) != 0 };

		//--------- Keyboard ---------
		const bool boost{ pKeyboardState[SDL_SCANCODE_LSHIFT] != 0 };
		const float step{ m_MoveSpeed * deltaTime * (boost ? m_BoostFactor : 1.f) };

		if (pKeyboardState[SDL_SCANCODE_W] || pKeyboardState[SDL_SCANCODE_UP])
			m_Origin += m_Forward * step;
		if (pKeyboardState[SDL_SCANCODE_S] || pKeyboardState[SDL_SCANCODE_DOWN])
			m_Origin -= m_Forward * step;
		if (pKeyboardState[SDL_SCANCODE_D] || pKeyboardState[SDL_SCANCODE_RIGHT])
			m_Origin += m_Right * step;
		if (pKeyboardState[SDL_SCANCODE_A] || pKeyboardState[SDL_SCANCODE_LEFT])
			m_Origin -= m_Right * step;

		//--------- Mouse ---------
		//Mouse deltas are already per-frame movement, so they are not scaled by deltaTime.
		const float mouseMove{ m_MouseMoveSpeed * (boost ? m_BoostFactor : 1.f) };

		if (leftMouse && rightMouse)
		{
			//Move along the world up axis
			m_Origin.y -= static_cast<float>(mouseY) * mouseMove;
		}
		else if (rightMouse)
		{
			m_TotalYaw += static_cast<float>(mouseX) * m_MouseRotateSpeed;
			m_TotalPitch -= static_cast<float>(mouseY) * m_MouseRotateSpeed;
		}
		else if (leftMouse)
		{
			m_Origin -= m_Forward * (static_cast<float>(mouseY) * mouseMove);
			m_TotalYaw += static_cast<float>(mouseX) * m_MouseRotateSpeed;
		}

		m_TotalPitch = Clamp(m_TotalPitch, -m_MaxPitch, m_MaxPitch);

		CalculateViewMatrix();
	}
}
