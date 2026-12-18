#pragma once

namespace dae
{
	//The console uses one colour per category, matching how the key bindings are grouped:
	//yellow for the shared keys, green for hardware only, magenta for software only.
	enum class ConsoleColor
	{
		Default,
		Shared,
		Hardware,
		Software
	};

	void SetConsoleColor(ConsoleColor color);

	//Printed once at start-up so the controls are visible without opening the assignment
	void PrintKeyBindings();
}
