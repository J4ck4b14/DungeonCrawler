#include "TerminalDisplay.h"

#include <iostream>

#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#elif defined(__unix__) || defined(__APPLE__)
#include <sys/ioctl.h>
#include <unistd.h>
#endif

namespace TerminalDisplay {

Size GetSize(){
#ifdef _WIN32
    CONSOLE_SCREEN_BUFFER_INFO info{};
    if(GetConsoleScreenBufferInfo(GetStdHandle(STD_OUTPUT_HANDLE),&info))
        return {info.srWindow.Right-info.srWindow.Left+1,info.srWindow.Bottom-info.srWindow.Top+1};
#elif !defined(__EMSCRIPTEN__) && (defined(__unix__) || defined(__APPLE__))
    winsize size{};
    if(ioctl(STDOUT_FILENO,TIOCGWINSZ,&size)==0&&size.ws_col>0&&size.ws_row>0)
        return {size.ws_col,size.ws_row};
#endif
    return {};
}
void MoveCursorTo(int column,int row){
#ifdef _WIN32
    std::cout.flush();
    const HANDLE output=GetStdHandle(STD_OUTPUT_HANDLE);
    CONSOLE_SCREEN_BUFFER_INFO info{};
    if(GetConsoleScreenBufferInfo(output,&info)&&SetConsoleCursorPosition(output,
        COORD{static_cast<SHORT>(info.srWindow.Left+column),static_cast<SHORT>(info.srWindow.Top+row)}))return;
#endif
    std::cout << "\x1b[" << row+1 << ";" << column+1 << "H";
}
void SetStyle(Style style){
#ifdef _WIN32
    std::cout.flush();
    const HANDLE output=GetStdHandle(STD_OUTPUT_HANDLE);
    CONSOLE_SCREEN_BUFFER_INFO info{};
    if(GetConsoleScreenBufferInfo(output,&info)){
        static const WORD original=info.wAttributes;
        WORD value=original;
        constexpr WORD bright=FOREGROUND_INTENSITY;
        constexpr WORD white=FOREGROUND_RED|FOREGROUND_GREEN|FOREGROUND_BLUE;
        switch(style){
            case Style::Default:break;
            case Style::Dim:value=white;break;
            case Style::Cue:value=FOREGROUND_GREEN|FOREGROUND_BLUE|bright;break;
            case Style::Impact:value=white|bright;break;
            case Style::Perfect:value=FOREGROUND_GREEN|bright;break;
            case Style::Block:value=FOREGROUND_RED|FOREGROUND_GREEN|bright;break;
            case Style::Miss:value=FOREGROUND_RED|bright;break;
        }
        if(style!=Style::Default)value|=original&0xF0;
        if(SetConsoleTextAttribute(output,value))return;
    }
#endif
    switch(style){
        case Style::Default:std::cout<<"\x1b[0m";break;
        case Style::Dim:std::cout<<"\x1b[0;90m";break;
        case Style::Cue:std::cout<<"\x1b[1;96m";break;
        case Style::Impact:std::cout<<"\x1b[1;97m";break;
        case Style::Perfect:std::cout<<"\x1b[1;92m";break;
        case Style::Block:std::cout<<"\x1b[1;93m";break;
        case Style::Miss:std::cout<<"\x1b[1;91m";break;
    }
}


void ClearImmediately() {
#ifdef _WIN32
	const HANDLE output = GetStdHandle(STD_OUTPUT_HANDLE);
	CONSOLE_SCREEN_BUFFER_INFO info{};
	if (output != INVALID_HANDLE_VALUE && GetConsoleScreenBufferInfo(output, &info)) {
		const DWORD cells = static_cast<DWORD>(info.dwSize.X) * info.dwSize.Y;
		const COORD origin{0, 0};
		DWORD written = 0;
		FillConsoleOutputCharacterA(output, ' ', cells, origin, &written);
		FillConsoleOutputAttribute(output, info.wAttributes, cells, origin, &written);
		SetConsoleCursorPosition(output, origin);
		return;
	}
#endif
	std::cout << "\x1b[2J\x1b[H";
}

void MoveCursorHome() {
#ifdef _WIN32
	const HANDLE output = GetStdHandle(STD_OUTPUT_HANDLE);
	if (output != INVALID_HANDLE_VALUE
		&& SetConsoleCursorPosition(output, COORD{0, 0})) {
		return;
	}
#endif
	std::cout << "\x1b[H";
}

void SetCursorVisible(bool visible) {
#ifdef _WIN32
	const HANDLE output = GetStdHandle(STD_OUTPUT_HANDLE);
	CONSOLE_CURSOR_INFO cursor{};
	if (output != INVALID_HANDLE_VALUE && GetConsoleCursorInfo(output, &cursor)) {
		cursor.bVisible = visible ? TRUE : FALSE;
		SetConsoleCursorInfo(output, &cursor);
		return;
	}
#endif
	std::cout << (visible ? "\x1b[?25h" : "\x1b[?25l");
	std::cout.flush();
}

} // namespace TerminalDisplay
