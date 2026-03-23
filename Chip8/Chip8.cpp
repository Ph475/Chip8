#include <cstdint>
#include <fstream>
#include <chrono>
#include <random>

const unsigned int START_ADDRESS = 0x200;
//16 characters for hexadecimal digits 0-F (displayed in 8x5 pixels), each character is 5 bytes, so 16 * 5 = 80 bytes
const unsigned int FONTSET_SIZE = 80;
const unsigned int FONTSET_START_ADDRESS = 0x50;
const unsigned int VIDEO_HEIGHT = 32;
const unsigned int VIDEO_WIDTH = 64;



class Chip8
{
	public:
    Chip8() : randGen(std::chrono::system_clock::now().time_since_epoch().count())
    {
	    // Initialize Program Counter to the start address
	    pc = START_ADDRESS;

        // Load fonts into memory
	    for (unsigned int i = 0; i < FONTSET_SIZE; ++i)
	    {
	    	memory[FONTSET_START_ADDRESS + i] = fontset[i];
	    }
        
        // Initialize RNG
		randByte = std::uniform_int_distribution<int>(0, 255);

        // Set up function pointer table
		table[0x0] = &Chip8::Table0;
		table[0x1] = &Chip8::OP_1nnn;
		table[0x2] = &Chip8::OP_2nnn;
		table[0x3] = &Chip8::OP_3xkk;
		table[0x4] = &Chip8::OP_4xkk;
		table[0x5] = &Chip8::OP_5xy0;
		table[0x6] = &Chip8::OP_6xkk;
		table[0x7] = &Chip8::OP_7xkk;
		table[0x8] = &Chip8::Table8;
		table[0x9] = &Chip8::OP_9xy0;
		table[0xA] = &Chip8::OP_Annn;
		table[0xB] = &Chip8::OP_Bnnn;
		table[0xC] = &Chip8::OP_Cxkk;
		table[0xD] = &Chip8::OP_Dxyn;
		table[0xE] = &Chip8::TableE;
		table[0xF] = &Chip8::TableF;

		for (size_t i = 0; i <= 0xE; i++)
		{
			table0[i] = &Chip8::OP_NULL;
			table8[i] = &Chip8::OP_NULL;
			tableE[i] = &Chip8::OP_NULL;
		}

		table0[0x0] = &Chip8::OP_00E0;
		table0[0xE] = &Chip8::OP_00EE;

		table8[0x0] = &Chip8::OP_8xy0;
		table8[0x1] = &Chip8::OP_8xy1;
		table8[0x2] = &Chip8::OP_8xy2;
		table8[0x3] = &Chip8::OP_8xy3;
		table8[0x4] = &Chip8::OP_8xy4;
		table8[0x5] = &Chip8::OP_8xy5;
		table8[0x6] = &Chip8::OP_8xy6;
		table8[0x7] = &Chip8::OP_8xy7;
		table8[0xE] = &Chip8::OP_8xyE;

		tableE[0x1] = &Chip8::OP_ExA1;
		tableE[0xE] = &Chip8::OP_Ex9E;

		for (size_t i = 0; i <= 0x65; i++)
		{
			tableF[i] = &Chip8::OP_NULL;
		}

		tableF[0x07] = &Chip8::OP_Fx07;
		tableF[0x0A] = &Chip8::OP_Fx0A;
		tableF[0x15] = &Chip8::OP_Fx15;
		tableF[0x18] = &Chip8::OP_Fx18;
		tableF[0x1E] = &Chip8::OP_Fx1E;
		tableF[0x29] = &Chip8::OP_Fx29;
		tableF[0x33] = &Chip8::OP_Fx33;
		tableF[0x55] = &Chip8::OP_Fx55;
		tableF[0x65] = &Chip8::OP_Fx65;
    }

    void Table0()
	{
		((*this).*(table0[opcode & 0x000Fu]))();
	}

	void Table8()
	{
		((*this).*(table8[opcode & 0x000Fu]))();
	}

	void TableE()
	{
		((*this).*(tableE[opcode & 0x000Fu]))();
	}

	void TableF()
	{
		((*this).*(tableF[opcode & 0x00FFu]))();
	}

	void OP_NULL()
	{}

    void Cycle()
    {
	    // Fetch
    	opcode = (memory[pc] << 8u) | memory[pc + 1];

	    // Increment the PC before we execute anything
	    pc += 2;

	    // Decode and Execute
    	((*this).*(table[(opcode & 0xF000u) >> 12u]))();

    	// Decrement the delay timer if it's been set
    	if (delayTimer > 0)
    	{
    		--delayTimer;
	    }

	    // Decrement the sound timer if it's been set
	    if (soundTimer > 0)
	    {
	    	--soundTimer;
	    }
    }

    void LoadROM(char const* filename)
    {
	    // Open the file as a stream of binary and move the file pointer to the end
	    std::ifstream file(filename, std::ios::binary | std::ios::ate);

	    if (file.is_open())
	    {
	    	// Get size of file and allocate a buffer to hold the contents
		    std::streampos size = file.tellg();
		    char* buffer = new char[size];

		    // Go back to the beginning of the file and fill the buffer
		    file.seekg(0, std::ios::beg);
		    file.read(buffer, size);
		    file.close();

		    // Load the ROM contents into the Chip8's memory, starting at 0x200
		    for (long i = 0; i < size; ++i)
		    {
			    memory[START_ADDRESS + i] = buffer[i];
	    	}

	    	// Free the buffer
		    delete[] buffer;
    	}
    }

    // Clear the display (CLS)
    void OP_00E0()
    {
	    memset(video, 0, sizeof(video));
    }

    // Return from a subroutine (RET)
    void OP_00EE()
    {
	    --sp;
	    pc = stack[sp];
    }

    //Jump to location nnn (JP addr)
    void OP_1nnn()
    {
	    uint16_t address = opcode & 0x0FFFu;
	    pc = address;
    }

    //Call subroutine at nnn (CALL addr)
    void OP_2nnn()
    {
	    uint16_t address = opcode & 0x0FFFu;

	    stack[sp] = pc;
	    ++sp;
	    pc = address;
    }
    
    //Skip next instruction if Vx = kk (SE Vx, byte)
    void OP_3xkk()
    {
	    uint8_t Vx = (opcode & 0x0F00u) >> 8u;
	    uint8_t byte = opcode & 0x00FFu;

	    if (registers[Vx] == byte)
	    {
		    pc += 2;
	    }
    }

    //Skip next instruction if Vx != kk (SNE Vx, byte)
    void OP_4xkk()
    {
	    uint8_t Vx = (opcode & 0x0F00u) >> 8u;
	    uint8_t byte = opcode & 0x00FFu;

    	if (registers[Vx] != byte)
	    {
		    pc += 2;
	    }
    }

    //Skip next instruction if Vx = Vy (SE Vx, Vy)
    void OP_5xy0()
    {
	    uint8_t Vx = (opcode & 0x0F00u) >> 8u;
    	uint8_t Vy = (opcode & 0x00F0u) >> 4u;

	    if (registers[Vx] == registers[Vy])
	    {
		    pc += 2;
	    }
    }

    //Set Vx = kk (LD Vx, byte)
    void OP_6xkk()
    {
	    uint8_t Vx = (opcode & 0x0F00u) >> 8u;
    	uint8_t byte = opcode & 0x00FFu;

	    registers[Vx] = byte;
    }

    //Set Vx = Vx + kk (ADD Vx, byte)
    void OP_7xkk()
    {
	    uint8_t Vx = (opcode & 0x0F00u) >> 8u;
    	uint8_t byte = opcode & 0x00FFu;

	    registers[Vx] += byte;
    }

    //Set Vx = Vy (LD Vx, Vy)
    void OP_8xy0()
    {
	    uint8_t Vx = (opcode & 0x0F00u) >> 8u;
	    uint8_t Vy = (opcode & 0x00F0u) >> 4u;

	    registers[Vx] = registers[Vy];
    }

    //Set Vx = Vx OR Vy (OR Vx, Vy)
    void OP_8xy1()
    {
	    uint8_t Vx = (opcode & 0x0F00u) >> 8u;
	    uint8_t Vy = (opcode & 0x00F0u) >> 4u;

    	registers[Vx] |= registers[Vy];
    }

    //Set Vx = Vx AND Vy (AND Vx, Vy)
    void OP_8xy2()
    {
	    uint8_t Vx = (opcode & 0x0F00u) >> 8u;
	    uint8_t Vy = (opcode & 0x00F0u) >> 4u;

	    registers[Vx] &= registers[Vy];
    }

    //Set Vx = Vx XOR Vy (XOR Vx, Vy)
    void OP_8xy3()
    {
	    uint8_t Vx = (opcode & 0x0F00u) >> 8u;
    	uint8_t Vy = (opcode & 0x00F0u) >> 4u;

	    registers[Vx] ^= registers[Vy];
    }

    //Set Vx = Vx + Vy, if sum is greater than a byte, register VF is set to 1 as a flag (ADD Vx, Vy)
    void OP_8xy4()
    {
	    uint8_t Vx = (opcode & 0x0F00u) >> 8u;
	    uint8_t Vy = (opcode & 0x00F0u) >> 4u;

	    uint16_t sum = registers[Vx] + registers[Vy];

	    if (sum > 255U)
	    {
		    registers[0xF] = 1;
	    }
	    else
	    {
		    registers[0xF] = 0;
	    }

	    registers[Vx] = sum & 0xFFu;
    }

    //Set Vx = Vx - Vy, if Vx is greater than Vy, register VF is set to 1 (SUB Vx, Vy)
    void OP_8xy5()
    {
	    uint8_t Vx = (opcode & 0x0F00u) >> 8u;
	    uint8_t Vy = (opcode & 0x00F0u) >> 4u;

	    if (registers[Vx] > registers[Vy])
	    {
		    registers[0xF] = 1;
	    }
	    else
	    {
	    	registers[0xF] = 0;
    	}

	    registers[Vx] -= registers[Vy];
    }

    //Set Vx = Vx SHR 1, if the least significant bit of Vx is 1, register VF is set to 1 (SHR Vx)
    void OP_8xy6()
    {
	    uint8_t Vx = (opcode & 0x0F00u) >> 8u;

	    // Save LSB in VF
	    registers[0xF] = (registers[Vx] & 0x1u);

	    registers[Vx] >>= 1;
    }

    //Set Vx = Vy - Vx, if Vy is greater than Vx, register VF is set to 1 (SUBN Vx, Vy)
    void OP_8xy7()
    {
	    uint8_t Vx = (opcode & 0x0F00u) >> 8u;
    	uint8_t Vy = (opcode & 0x00F0u) >> 4u;

	    if (registers[Vy] > registers[Vx])
	    {
	    	registers[0xF] = 1;
    	}
	    else
	    {
	    	registers[0xF] = 0;
	    }

	    registers[Vx] = registers[Vy] - registers[Vx];
    }

    //Set Vx = Vx SHL 1, if the most significant bit of Vx is 1, register VF is set to 1 (SHL Vx)
    void OP_8xyE()
    {
    	uint8_t Vx = (opcode & 0x0F00u) >> 8u;

	    // Save MSB in VF
    	registers[0xF] = (registers[Vx] & 0x80u) >> 7u;

	    registers[Vx] <<= 1;
    }   

    //Skip next instruction if Vx != Vy (SNE Vx, Vy)
    void OP_9xy0()
    {
	    uint8_t Vx = (opcode & 0x0F00u) >> 8u;
    	uint8_t Vy = (opcode & 0x00F0u) >> 4u;

	    if (registers[Vx] != registers[Vy])
	    {
	    	pc += 2;
	    }
    }

    //Set index = nnn (LD I, addr)
    void OP_Annn()
    {
    	uint16_t address = opcode & 0x0FFFu;

	    index = address;
    }

    //Jump to location nnn + V0 (JP V0, addr)
    void OP_Bnnn()
    {
    	uint16_t address = opcode & 0x0FFFu;

	    pc = registers[0] + address;
    }

    //Set Vx = random byte AND kk (RND Vx, byte)
    void OP_Cxkk()
    {
	    uint8_t Vx = (opcode & 0x0F00u) >> 8u;
	    uint8_t byte = opcode & 0x00FFu;

	    registers[Vx] = static_cast<uint8_t>(randByte(randGen)) & byte;
    }

    //Display n-byte sprite starting at memory location I at (Vx, Vy), set VF = collision (DRW Vx, Vy, nibble)
    void OP_Dxyn()
    {
	    uint8_t Vx = (opcode & 0x0F00u) >> 8u;
	    uint8_t Vy = (opcode & 0x00F0u) >> 4u;
	    uint8_t height = opcode & 0x000Fu;

	    // Wrap if going beyond screen boundaries
	    uint8_t xPos = registers[Vx] % VIDEO_WIDTH;
	    uint8_t yPos = registers[Vy] % VIDEO_HEIGHT;

	    registers[0xF] = 0;

	    for (unsigned int row = 0; row < height; ++row)
	    {
		    uint8_t spriteByte = memory[index + row];

		    for (unsigned int col = 0; col < 8; ++col)
		    {
			    uint8_t spritePixel = spriteByte & (0x80u >> col);
			    uint32_t* screenPixel = &video[(yPos + row) * VIDEO_WIDTH + (xPos + col)];

			    // Sprite pixel is on
			    if (spritePixel)
			    {
				    // Screen pixel also on - collision
				    if (*screenPixel == 0xFFFFFFFF)
				    {
					    registers[0xF] = 1;
				    }

				    // Effectively XOR with the sprite pixel
				    *screenPixel ^= 0xFFFFFFFF;
			    }
		    }
	    }
    }

    //Skip next instruction if key with the value of Vx is pressed (SKP Vx)
    void OP_Ex9E()
    {
    	uint8_t Vx = (opcode & 0x0F00u) >> 8u;

    	uint8_t key = registers[Vx];

	    if (keypad[key])
	    {
		    pc += 2;
	    }
    }

    //Skip next instruction if key with the value of Vx is not pressed (SKNP Vx)
    void OP_ExA1()
    {
	    uint8_t Vx = (opcode & 0x0F00u) >> 8u;

    	uint8_t key = registers[Vx];

	    if (!keypad[key])
	    {
		    pc += 2;
	    }
    }

    //Set Vx = delay timer value (LD Vx, DT)
    void OP_Fx07()
    {
    	uint8_t Vx = (opcode & 0x0F00u) >> 8u;

	    registers[Vx] = delayTimer;
    }

    //Wait for a key press, store the value of the key in Vx (LD Vx, K)
    void OP_Fx0A()
    {
	    uint8_t Vx = (opcode & 0x0F00u) >> 8u;
        
	    bool keyFound = false;
        for (unsigned int i = 0; i < 16; ++i)
        {
            if (keypad[i])
            {
                registers[Vx] = i;
                keyFound = true;
                break;
            }
        }

        if (!keyFound) 
        {
            pc -= 2;
        }
    }

    //Set delay timer = Vx (LD DT, Vx)
    void OP_Fx15()
    {
	    uint8_t Vx = (opcode & 0x0F00u) >> 8u;

	    delayTimer = registers[Vx];
    }

    //Set sound timer = Vx (LD ST, Vx)
    void OP_Fx18()
    {
	    uint8_t Vx = (opcode & 0x0F00u) >> 8u;

	    soundTimer = registers[Vx];
    }

    //Add Vx to index (ADD I, Vx)
    void OP_Fx1E()
    {
    	uint8_t Vx = (opcode & 0x0F00u) >> 8u;

    	index += registers[Vx];
    }
    
    //Set index to location of sprite for digit Vx (LD F, Vx)
    void OP_Fx29()
    {
	    uint8_t Vx = (opcode & 0x0F00u) >> 8u;
	    uint8_t digit = registers[Vx];

	    index = FONTSET_START_ADDRESS + (5 * digit);
    }

    //Store BCD representation of Vx in index, index+1, and index+2 (LD B, Vx)
    void OP_Fx33()
    {
	    uint8_t Vx = (opcode & 0x0F00u) >> 8u;
	    uint8_t value = registers[Vx];

	    // Ones-place
	    memory[index + 2] = value % 10;
	    value /= 10;

	    // Tens-place
	    memory[index + 1] = value % 10;
	    value /= 10;

	    // Hundreds-place
	    memory[index] = value % 10;
    }

    //Store registers V0 through Vx in memory starting at index (LD [I], Vx)
    void OP_Fx55()
    {
    	uint8_t Vx = (opcode & 0x0F00u) >> 8u;

	    for (uint8_t i = 0; i <= Vx; ++i)
	    {
	    	memory[index + i] = registers[i];
	    }
    }

    //Read registers V0 through Vx from memory starting at index (LD Vx, [I])
    void OP_Fx65()
    {
    	uint8_t Vx = (opcode & 0x0F00u) >> 8u;

	    for (uint8_t i = 0; i <= Vx; ++i)
	    {
	    	registers[i] = memory[index + i];
	    }
    }

    //16 8-bit registers
	uint8_t registers[16]{};
    //4096 bytes of memory
	uint8_t memory[4096]{};
    //16-bit index register, memory adress for use in operations
	uint16_t index{};
    //Program counter, starts at 0x200, holds the adress of next instruction to execute
	uint16_t pc{};
    //Stack for storing return addresses when subroutines are called, 16 levels
	uint16_t stack[16]{};
    //Stack pointer, points to the top of the stack (most recent value placed)
	uint8_t sp{};
    //Delay timer, counts down at clock cycle when non-zero
	uint8_t delayTimer{};
    //Sound timer, same behavior as delay timer but also makes a sound when non-zero
	uint8_t soundTimer{};
    /*16 input keys, each can be pressed or not pressed
    Keypad       Keyboard
    +-+-+-+-+    +-+-+-+-+
    |1|2|3|C|    |1|2|3|4|
    +-+-+-+-+    +-+-+-+-+
    |4|5|6|D|    |Q|W|E|R|
    +-+-+-+-+ => +-+-+-+-+
    |7|8|9|E|    |A|S|D|F|
    +-+-+-+-+    +-+-+-+-+
    |A|0|B|F|    |Z|X|C|V|
    +-+-+-+-+    +-+-+-+-+
    */
	uint8_t keypad[16]{};
    //64x32 pixel monochrome display, each pixel can be 0x00000000 (off) or 0xFFFFFFFF (on)
	uint32_t video[64 * 32]{};
    //Current opcode being executed
	uint16_t opcode;

	uint8_t fontset[FONTSET_SIZE] =
	{
		0xF0, 0x90, 0x90, 0x90, 0xF0, // 0
		0x20, 0x60, 0x20, 0x20, 0x70, // 1
		0xF0, 0x10, 0xF0, 0x80, 0xF0, // 2
		0xF0, 0x10, 0xF0, 0x10, 0xF0, // 3
		0x90, 0x90, 0xF0, 0x10, 0x10, // 4
		0xF0, 0x80, 0xF0, 0x10, 0xF0, // 5
		0xF0, 0x80, 0xF0, 0x90, 0xF0, // 6
		0xF0, 0x10, 0x20, 0x40, 0x40, // 7
		0xF0, 0x90, 0xF0, 0x90, 0xF0, // 8
		0xF0, 0x90, 0xF0, 0x10, 0xF0, // 9
		0xF0, 0x90, 0xF0, 0x90, 0x90, // A
		0xE0, 0x90, 0xE0, 0x90, 0xE0, // B
		0xF0, 0x80, 0x80, 0x80, 0xF0, // C
		0xE0, 0x90, 0x90, 0x90, 0xE0, // D
		0xF0, 0x80, 0xF0, 0x80, 0xF0, // E
		0xF0, 0x80, 0xF0, 0x80, 0x80  // F
	};

    typedef void (Chip8::*Chip8Func)();
	Chip8Func table[0xF + 1];
	Chip8Func table0[0xE + 1];
	Chip8Func table8[0xE + 1];
	Chip8Func tableE[0xE + 1];
	Chip8Func tableF[0x65 + 1];

    std::default_random_engine randGen;
	std::uniform_int_distribution<int> randByte;
};
