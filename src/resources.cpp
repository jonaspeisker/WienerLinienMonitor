#include "resources.h"

String StringDatabase::GetWiFissid() {
  return "Wiener Linien Monitor";
}

String StringDatabase::GetRBLPrompt() {
  return String(RBLPrompt);
}

String StringDatabase::GetEVAPrompt() {
  return String(EVAPrompt);
}

String StringDatabase::GetRBLFilterPrompt() {
  return String(RBLFilterPrompt);
}

String StringDatabase::GetEVAFilterPrompt() {
  return String(EVAFilterPrompt);
}

String StringDatabase::GetPowerModePrompt() {
  return String(EcoPrompt);
}

String StringDatabase::GetIconsPrompt() {
  return String(IconsPrompt);
}
