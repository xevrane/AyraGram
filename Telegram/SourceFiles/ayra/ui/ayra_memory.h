// This is the source code of AyraGram for Desktop.
#pragma once

class History;

namespace Ayra {

// Gives unused memory back to the system
// when nobody has been using the app for a while.
void StartMemoryCare();

// Chats that were left long ago give up their ready to paint messages.
void ChatShown(not_null<History*> history);
void ChatHidden(not_null<History*> history);

} // namespace Ayra
