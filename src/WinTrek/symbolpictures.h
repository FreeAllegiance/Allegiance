#ifndef _SYMBOLPICTURES_H_
#define _SYMBOLPICTURES_H_

#include <radarsymbols.h>

// The symbols of the Modern style (src/Inc/radarsymbols.h) as pictures, for the panels that show one beside a text: the target and the row of the small map.
// They are white, and the panel gives them their color.

// LoadRadarIcon calls this for every old picture that it loads, because a ship or a base only hands out the picture and not its name.
void RememberIconName(Surface* psurfaceIcon, const std::string& strName);

RadarSymbolInfo GetModelSymbol(ImodelIGC* pmodel);

// Returns the half size including the edge and any upgrade dots.
float DrawRadarSymbol(Context* pcontext, const RadarSymbolInfo& symbol, const Color& color, float size, const Point& point);
void DrawNameText(Context* pcontext, IEngineFont* pfont, const Color& color, const Point& point, const ZString& str, float edge);

RadarSymbolInfo GetFleetSymbolFor(Surface* icon);

RadarSymbolInfo GetThingSymbol(Surface* icon, RadarSymbolInfo current, bool modern);

Surface* GetThingPicture(Surface* icon, const RadarSymbolInfo& current);

// The picture of a symbol, or null if Artwork doesn't have it
std::string GetFleetFile(const RadarSymbolInfo& symbol);  // the picture of a ship or a base in flying/symbols, without ".png". Empty for anything else
Surface* GetSymbolPicture(const RadarSymbolInfo& symbol);
Surface* GetSymbolPicture(const std::string& strFile);  // the name of the file without ".png"

// The one that stands for an old picture, or the old picture if there is none
Surface* GetSymbolPictureFor(Surface* psurfaceIcon);

#endif
