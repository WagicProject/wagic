#ifndef _TRANSLATEKEYS_H_
#define _TRANSLATEKEYS_H_

#include <utility>
#include <string>
#include "JGE.h"
#include "WResource_Fwd.h"

namespace ButtonHints
{
    // Resolve against the live control bindings. Only format authored prompts.
    JQuadPtr icon(JButton action);
    void draw(JButton action, float x, float y, float scale);
    // The buttons inside a text are pictures, not words
    void drawInTexts();
    std::string text(const char * message);
    std::string expand(std::string result);
}

typedef pair<string, JQuad*> KeyRep;
const KeyRep& translateKey(LocalKeySym);
const KeyRep& translateKey(JButton);

#endif
