#ifndef _TEXTURESIZE_H_
#define _TEXTURESIZE_H_

// The rule for the saved texture size level. It takes plain values and needs no other header, so tests can call it.

// The level to use: 0 is 256 pixels, 1 is 512, 2 is 1,024 and 3 is 2,048, the most the engine takes. A larger level becomes 3 and a
// negative one the default.
inline int GetTextureSizeLevel(int levelSaved, int levelDefault)
{
    if (levelSaved < 0)
        return levelDefault;
    return levelSaved > 3 ? 3 : levelSaved;
}

#endif
