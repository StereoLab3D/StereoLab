# Artwork and dependencies

The normal build uses the C source, shaders, `Makefile`, `icon.png` and packed runtime assets under `romfs/`. The root `ui/` directory is unnecessary: the loader already prefers the bundled assets and retains the legacy SD-card fallback for compatibility. No font files or art-generation steps are required.

The optional **StereoLab 1.6.0 artwork source companion** contains editable artwork, model sources and optional packing scripts. Extract it over a separate working copy of the repository when changing artwork. Some historic packers require original external inputs or separately obtained fonts and do not reproduce the current atlases by themselves. The original development checkpoint is the archive of old reference mockups and discarded assets.

Both GLTF models are source artwork for generated biome mesh headers used by the app. They are not required for a normal build. Retain them in the artwork-source companion rather than treating them as unused content. When distributing GPL-covered assets, make the corresponding preferred editable source available with the release; separate artwork terms must not restrict GPL rights to covered material. Only redistribute art and font-derived assets for which you have permission.

The source-code license is GPL-3.0-only. Third-party notices and rights remain applicable. Inter raster assets are accompanied by [INTER-LICENSE.txt](licenses/INTER-LICENSE.txt). No OTF, TTF, WOFF or WOFF2 font files are included. The original title font is not provided or licensed here.

The project links to devkitPro's libctru, Citro2D, Citro3D, libjpeg-turbo, curl, mbedTLS and zlib. These are installed separately and their respective licenses apply. Official binary distributions should include applicable dependency notices. Nintendo and Nintendo 3DS are third-party trademarks.

Documentation screenshots and sample photo art require appropriate redistribution permissions. The two GIFs alternate real left/right eye captures.
