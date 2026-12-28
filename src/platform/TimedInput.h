#pragma once

namespace TimedInput {

void BeginSession();
void EndSession();
void SynchronizeDisplay();
void Flush();
int WaitForKey(int timeoutMs);
bool IsRealtimeSupported();

} // namespace TimedInput
