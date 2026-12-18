#include "ConsoleUtils.h"

#include <iostream>
#include <Windows.h>

namespace dae
{
	void SetConsoleColor(ConsoleColor color)
	{
		WORD attribute{};
		switch (color)
		{
		case ConsoleColor::Shared:
			attribute = FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_INTENSITY;   //yellow
			break;
		case ConsoleColor::Hardware:
			attribute = FOREGROUND_GREEN | FOREGROUND_INTENSITY;                    //green
			break;
		case ConsoleColor::Software:
			attribute = FOREGROUND_RED | FOREGROUND_BLUE | FOREGROUND_INTENSITY;    //magenta
			break;
		case ConsoleColor::Default:
		default:
			attribute = FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE;        //light grey
			break;
		}

		SetConsoleTextAttribute(GetStdHandle(STD_OUTPUT_HANDLE), attribute);
	}

	void PrintKeyBindings()
	{
		SetConsoleColor(ConsoleColor::Shared);
		std::cout
			<< "[Key Bindings - SHARED]\n"
			<< "   [F1]  Toggle Rasterizer Mode (HARDWARE/SOFTWARE)\n"
			<< "   [F2]  Toggle Vehicle Rotation (ON/OFF)\n"
			<< "   [F9]  Cycle CullMode (BACK/FRONT/NONE)\n"
			<< "   [F10] Toggle Uniform ClearColor (ON/OFF)\n"
			<< "   [F11] Toggle Print FPS (ON/OFF)\n"
			<< '\n';

		SetConsoleColor(ConsoleColor::Hardware);
		std::cout
			<< "[Key Bindings - HARDWARE]\n"
			<< "   [F3]  Toggle FireFX (ON/OFF)\n"
			<< "   [F4]  Cycle Sampler State (POINT/LINEAR/ANISOTROPIC)\n"
			<< '\n';

		SetConsoleColor(ConsoleColor::Software);
		std::cout
			<< "[Key Bindings - SOFTWARE]\n"
			<< "   [F5]  Cycle Shading Mode (COMBINED/OBSERVED_AREA/DIFFUSE/SPECULAR)\n"
			<< "   [F6]  Toggle NormalMap (ON/OFF)\n"
			<< "   [F7]  Toggle DepthBuffer Visualization (ON/OFF)\n"
			<< "   [F8]  Toggle BoundingBox Visualization (ON/OFF)\n"
			<< '\n';

		SetConsoleColor(ConsoleColor::Default);
	}
}
