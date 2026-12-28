#ifndef _scriptvalue_h_
#define _scriptvalue_h_

//////////////////////////////////////////////////////////////////////////////
//
// Values that the game changes and a screen's script shows
//
//////////////////////////////////////////////////////////////////////////////

template <typename T>
void SetIfChanged(SimpleModifiableValue<T>* pvalue, const T& value)
{
    if (!(pvalue->GetValue() == value))
        pvalue->SetValue(value);
}

// Scripts look for exactly this type.
template <typename T>
std::shared_ptr<Exposer> Expose(SimpleModifiableValue<T>* pvalue)
{
    return TypeExposer<TRef<TStaticValue<T>>>::Create((TStaticValue<T>*)pvalue);
}

// Without alpha, a picture would be a dark square: a script doesn't add it to what is behind it, as the radar does.
inline bool IsForScript(Surface* psurface)
{
    return psurface && psurface->GetSize().X() > 0 && psurface->GetSize().Y() > 0 && psurface->GetPixelFormat()->AlphaMask() != 0;
}

#endif
