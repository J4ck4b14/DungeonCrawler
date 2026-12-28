#pragma once

namespace TerminalDisplay {

struct Size {int columns=80, rows=24;};
enum class Style {Default, Dim, Cue, Impact, Perfect, Block, Miss};
Size GetSize();
void MoveCursorTo(int column,int row);
void SetStyle(Style style);
void ClearImmediately();
void MoveCursorHome();
void SetCursorVisible(bool visible);

} // namespace TerminalDisplay
