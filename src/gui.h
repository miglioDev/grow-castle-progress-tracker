#ifndef GUI_H
#define GUI_H

struct ImFont;

void ShowApplication();
// call before shutdown.
void SavePendingInputs();
ImFont* GetUiBoldFont();
ImFont* GetUiHeaderFont();
ImFont* GetUiHeroFont();

#endif // GUI_H
