/* setfont.c - set the font of the console this program runs in (used only
 * to fit wide program output into the screenshot window). usage: setfont 15 */
#include <windows.h>
#include <stdlib.h>
#include <wchar.h>
int main(int argc, char **argv)
{
    CONSOLE_FONT_INFOEX f;
    ZeroMemory(&f, sizeof f);
    f.cbSize = sizeof f;
    HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
    GetCurrentConsoleFontEx(h, FALSE, &f);
    f.dwFontSize.X = 0;
    f.dwFontSize.Y = (SHORT)atoi(argc > 1 ? argv[1] : "15");
    f.FontFamily = FF_DONTCARE;
    f.FontWeight = FW_NORMAL;
    wcscpy(f.FaceName, L"Consolas");
    return SetCurrentConsoleFontEx(h, FALSE, &f) ? 0 : 1;
}
