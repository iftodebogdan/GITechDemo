#ifndef SYNESTHESIA3D_EXPORT_H
#define SYNESTHESIA3D_EXPORT_H

#ifndef SYNESTHESIA3D_DLL
#ifdef SYNESTHESIA3D_EXPORTS
#define SYNESTHESIA3D_DLL __declspec(dllexport) /**< @brief Export/import directive keyword. */
#else
#define SYNESTHESIA3D_DLL __declspec(dllimport) /**< @brief Export/import directive keyword. */
#endif
#endif // SYNESTHESIA3D_DLL

#endif // SYNESTHESIA3D_EXPORT_H
