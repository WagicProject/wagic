#ifndef JPICTURE_H
#define JPICTURE_H

#include "JTypes.h"

#ifdef PSP
/*
** A JPEG that becomes a texture a piece at a time, so that the game goes on in between: a picture of a card takes the PSP two or
** three frames. No thread is involved: whoever wants the picture calls Step() once per frame.
** JRenderer::LoadTexture uses the same code and does it in one go.
*/
class JPicture
{
public:
	JPicture();
	~JPicture();

	//Reads the whole file into memory. False: there is no such file (or no memory for it)
	bool Open(const char* filename, int mode, int textureFormat);

	//Works on it until the clock of sceKernelGetSystemTimeLow() shows *until, or until it is finished without one.
	//True: it is finished. A broken file is finished too, but has no texture
	bool Step(const unsigned int* until = NULL);

	//The finished texture belongs to the caller. NULL: the file is broken, or memory ran out
	JTexture* Take();

	//Lets go of everything
	void Close();

	struct State; //only JGfx.cpp knows what is in it

private:
	State* mState;

	JPicture(const JPicture&);
	JPicture& operator=(const JPicture&);
};
#endif

#endif
