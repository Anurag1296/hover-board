#include <iostream> 
#include "HoverBoardEngine.h"
#include <chrono>
#include <thread>

int main( int argc, char* argv[])
{
	if (argc == 1) 
	{
		std::cout << "There is not path that is provided, please provide path to store HoverBoard" << std::endl;
		return 0;
	}

	if (argc == 2)
	{
		std::shared_ptr<HoverBoard::HoverBoardEngine> ptr = std::make_shared<HoverBoard::HoverBoardEngine>("/dev/i2c-1", argv[1],
				0x68, std::chrono::milliseconds(100));
		if(!ptr ->xConnectHoverBoard())
		{
			std::cout << "Failed to connect to HoverBoard" << std::endl;
			return 1;
		}
		if(!ptr ->xStart())
		{
			std::cout << "Failed to start HoverBoard" << std::endl;
			return 1;
		}
		using State = HoverBoard::HoverBoardEngine::ConnectionState;
		while (true)
		{
			if(ptr->xGetConnectionState() == State::Error)
			{
				std::cout << "HoverBoard is in error state" << std::endl;
				return 1;
			}
			std::this_thread::sleep_for(std::chrono::milliseconds(100));
		}
		return ptr->xDisconnectHoverBoard() ? 0 : 1;
	}
	return 0;
	
}

