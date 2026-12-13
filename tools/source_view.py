"""Ordered view of main.c for host fixtures that extract real C routines.
Only expand the structural modules; other includes are left for each fixture.
"""
from pathlib import Path
import re
MODULES = {
    'slcommunity_upload_picker.h',
    'sledit_export.h',
    'sledit_pixels.h',
    'slgallery_art.h',
    'slgallery_badges.h',
    'slgallery_bottom.h',
    'slgallery_dates.h',
    'slgallery_inventory.h',
    'slgallery_navigation.h',
    'slgallery_preview.h',
    'slgallery_scan.h',
    'slgallery_selection.h',
    'slgallery_thumbs.h',
    'slgallery_top.h',
    'slshare_session.h',
    'slvideo_controls.h',
    'slvideo_library.h',
    'slvideo_playback.h',
    'slvideo_runtime.h',
    'slwallpaper_runtime.h',
}

def main_source(root=None):
    source = (Path(root) if root else Path(__file__).resolve().parents[1]) / 'source'
    def substitute(match):
        name = match.group(1)
        if name not in MODULES:
            return match.group(0)
        return (source / name).read_text()
    return re.sub(r'^#include "([^"\n]+)"$', substitute, (source / 'main.c').read_text(), flags=re.M)
