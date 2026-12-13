#pragma once
/* Global Help overlay. No scene changes, no input forwarded during a drag or
 * modal; the same editor help panel is used in every supported screen. */
typedef struct {int x,y,w,h,id;const char *title,*body;} SLHelpTarget;
static SLHelpTarget gh_targets[64];static int gh_n;
static int gh_state,gh_context,gh_page,gh_focus=210,gh_pressed=-1,gh_id=-1,gh_ax,gh_ay;
static bool gh_select,gh_selectDrag,gh_touch,gh_legacy,gh_a;
static float gh_x,gh_y,gh_vx,gh_vy,gh_angle,gh_px,gh_py=300,gh_pvy,gh_originX,gh_originY,gh_phase;
static u64 gh_clock,gh_selectAt;
static const char *gh_title,*gh_body;
static const char *gh_self="Drag the question mark onto a red rectangle for help. Flick it away to dismiss. Press SELECT again to see physical controls.";
static void gh_add(int x,int y,int w,int h,int id,const char*t,const char*b){if(gh_n<64&&w>0&&h>0)gh_targets[gh_n++]=(SLHelpTarget){x,y,w,h,id,t,b};}
static int gh_screen(void){
 if(sharePanel)return 1;
 if(editorOpen)return sle_modal?10+sle_modal:20+sle_page();
 if(slc_mode)return 30+slc_mode+(slc_mode==1&&slc_read>=0?2:0);
 if(sls_active&&!uploadPicker)return sls_settings?35:sld_open?(sld_modal?40+sld_modal:36):37;
 if(videoPlayer&&!videoGalleryView){
#ifdef VPS_NATIVE_AVAILABLE
 if(videoSettingsOpen)return vps_modal?53:51+videoSettingsPage;
#endif
 return videoSettingsOpen?51:50;}
 if(inGallery){if(thumbCachePrompt)return 65;if(popup)return popupConfirm?61:60;if(dateSelectorOpen)return 62;if(filterOpen)return 63;if(settings){
#ifdef SGS_NATIVE_AVAILABLE
 if(sgs_modal)return 76;
#endif
 return 70+settingsPage;}return 64;}
 return sw_menu?(sw_menu==10?98:90+sw_menu):slh_debug?99:100+slh_page();
}
static void gh_register(int ctx){gh_n=0;
 if(ctx>=20&&ctx<=24){for(int i=sle_start[sle_page()];i<sle_start[sle_page()+1];i++){const SLEControl*c=&sle_controls[i];gh_add(c->x-2,sle_y(c)-2,c->w+4,c->kind==2?82:c->kind==3?18:39,c->id,NULL,NULL);}gh_add(145,0,175,25,SE_HEADER,NULL,NULL);gh_add(0,31,97,25,SE_EXPORT,NULL,NULL);for(int i=0;i<4;i++)gh_add(102+i*32,29,30,31,SE_FOLDER+i,NULL,NULL);return;}
 #define H(x,y,w,h,t,b) gh_add(x,y,w,h,-1,t,b)
#ifdef VPS_NATIVE_AVAILABLE
 if(ctx==51||ctx==52){for(int i=vps_start[videoSettingsPage];i<vps_start[videoSettingsPage+1];i++){const VPSControl*c=vps_controls+i;H(c->x-2,c->y-2,120,39,c->title,c->help);}H(0,32,80,23,"BACK","Return to the player.");H(85,30,30,30,"PRESETS","Save or apply video preferences.");H(115,30,30,30,"HELP","Drag the question mark onto a red rectangle. SELECT shows physical controls.");return;}
 if(ctx==53){H(95,86,138,42,"PRESET","Apply or delete this video preset.");H(95,131,138,42,"PRESET","Apply or delete this video preset.");H(127,190,70,27,"NEW","Save a named video preset.");H(105,175,120,18,"PAGES","Browse presets.");H(219,62,17,16,"CLOSE","Return to Video Settings.");return;}
#endif
#ifdef SGS_NATIVE_AVAILABLE
 if(ctx>=70&&ctx<=75){for(int i=sgs_start[settingsPage];i<sgs_start[settingsPage+1];i++){const SGSControl*c=&sgs_controls[i];if(!sgs_isLockedControl(i))H(c->x-2,c->y-2,c->w+4,39,c->title,c->help);}H(0,32,80,23,"BACK","Return to the gallery.");H(85,30,30,30,"PRESETS","Save and apply named gallery preferences. Privacy controls are excluded.");H(115,30,30,30,"HELP","Drag the question mark onto a red rectangle. SELECT opens physical controls.");if(settingsPage==3)H(176,165,31,31,"PREVIEW","Play the selected stereo reveal on the current photo.");if(ctx==74)H(55,197,241,14,"CACHE TARGET","Estimates the storage needed by the selected thumbnail cache mode. Existing caches, backups and filesystem overhead can use additional space.");return;}
 if(ctx==76){H(95,86,138,42,"PRESET","Apply or delete this gallery preset.");H(95,131,138,42,"PRESET","Apply or delete this gallery preset.");H(127,190,70,27,"NEW","Save a named gallery settings preset.");H(105,175,120,18,"PAGES","Browse presets.");H(219,62,17,16,"CLOSE","Return to Gallery Settings.");return;}
#endif

 if(ctx==1){H(47,86,134,134,"PHONE SCAN","Scan the QR code on a phone connected to the same Wi-Fi network.");H(203,41,70,27,"TRANSFER","Stop or resume the local sharing server.");H(186,150,70,23,"MPO","Include the original stereo photo.");H(186,173,70,23,"SBS","Prepare a side-by-side stereo JPEG.");H(257,22,17,16,"CLOSE","Close sharing and stop the server.");}
 else if(ctx==11||ctx==12){H(74,145,70,29,"YES","Approve the requested action.");H(172,145,70,29,"NO","Cancel or discard the requested action.");}
 else if(ctx==14){H(95,86,138,42,"PRESET","Apply or delete the saved color preset.");H(95,131,138,42,"PRESET","Apply or delete the saved color preset.");H(127,191,70,26,"NEW","Save the current color adjustments as a named preset.");H(105,175,120,19,"PAGES","Browse saved presets.");H(219,62,17,16,"CLOSE","Return to editing.");}
 else if(ctx==60){H(popupX+130,popupY+1,17,16,"CLOSE","Return to the gallery.");if(!uploadPicker){H(popupX+96,popupY+23,16,22,"SET VIEW","Save the current preview convergence and zoom.");H(popupX+112,popupY+23,15,22,"DELETE","Delete the selected media after confirmation.");H(popupX+127,popupY+23,15,22,"LOCK","Protect the selected media from editing or deletion.");}for(int i=0;i<(uploadPicker?2:4);i++){const char* const pt[]={"EDIT","CREATE","RESET","SHARE"};const char* const pb[]={"Open the image editor.","Create content from the selected photo.","Reset the saved view.","Share the photo over local Wi-Fi."};const char* const vt[]={"VIEW","PLAY","RESET","EDIT"};const char* const vb[]={"Change the video preview.","Open video playback.","Reset the saved view.","Open editing options."};bool v=selected>=0&&selected<photoCount&&photos[selected].isVideo;H(popupOptionButtonX(i),popupY+47+(i/2)*22,70,22,uploadPicker?(i?"NO":"YES"):v?vt[i]:pt[i],uploadPicker?"Confirm or cancel the submission.":v?vb[i]:pb[i]);}}
 else if(ctx==61){int x,y;/* confirmation panel is positioned relative to photo popup */ x=popupX;y=popupY+100;if(y+75>236)y=popupY-79;H(x,y,150,75,"CONFIRM","Confirm the selected action or cancel it.");}
 else if(ctx==62){H(19,57,130,17,"DATE SUMMARY","Shows the selected dates.");H(19,76,130,20,"MONTH / YEAR","Switch between month and year filters.");H(19,100,130,56,"DATES","Choose months or years to filter the gallery.");H(12,160,70,27,"CANCEL","Discard date filter changes.");H(82,160,70,27,"APPLY","Apply the selected dates.");}
 else if(ctx==63){for(int i=0;i<6;i++)H(171+i%2*73,59+i/2*22,70,20,"MEDIA FILTER","Toggle this media type in the gallery.");H(175,120,65,43,"FAVORITES / HIDDEN","Filter favorites or hidden photos according to the current mode.");H(240,120,72,43,"DATE SELECTOR","Filter by capture month or year.");H(167,160,70,30,"CLEAR","Clear the selected filters.");H(237,160,70,30,"APPLY","Apply the selected filters.");H(292,33,17,16,"CLOSE","Return to the gallery.");}
 else if(ctx==65){H(32,151,120,34,"YES","Apply the suggested thumbnail cache setting.");H(168,151,120,34,"NO","Keep the alternative cache setting.");}
 else if(ctx==64){H(0,28,320,160,"GALLERY","Choose a photo or video. Drag to scroll and select to preview.");H(0,189,42,27,"DENSITY","Change the number of thumbnails shown.");H(42,189,28,27,"PREVIOUS","Move to the previous gallery page.");H(70,189,180,27,"SCROLL","Drag to move through the gallery.");H(250,189,38,27,"NEXT","Move to the next gallery page.");H(288,189,32,27,"DENSITY","Increase thumbnail density.");H(8,217,90,23,"SETTINGS","Open gallery settings.");H(280,223,40,17,"HEART","Drag the heart onto a photo to change its favorite or hidden state.");H(292,0,28,25,"FILTER","Choose which media appears in the gallery.");}
 else if(ctx==31||ctx==33){H(126,39,19,23,"SOFTWARE UPDATE","Tap the light when shown, or hold L and press X inside Inbox. Yellow means optional; red means required. Declining the Home reminder hides it for this session; the Inbox light remains available. Download and installation require confirmation.");if(ctx==33){H(175,34,125,155,"MESSAGE","Read the selected message. Use the arrows to browse its pages.");H(284,9,21,23,"CLOSE","Return to the Inbox list.");H(173,194,70,27,"WRITE","Write a reply to this message when available.");H(247,196,23,20,"PREVIOUS","Read the previous page of the message.");H(278,196,23,20,"NEXT","Read the next page of the message.");}else{for(int i=0;i<3;i++){H(21,65+i*43,140,18,"MESSAGE","Select a message to read it.");H(19,83+i*43,70,24,"DELETE","Remove this message.");H(89,83+i*43,70,24,"READ","Open the message.");}H(35,198,110,25,"PAGES","Browse inbox pages.");H(146,39,20,23,"CLOSE","Close the inbox.");}}
 else if(ctx==32){H(156,13,153,188,"COMMENTS","Read comments for this photo.");H(163,201,70,29,"WRITE","Write a comment.");H(239,201,65,29,"PAGES","Browse comments.");}
 else if(ctx==37){H(8,28,286,189,"LIBRARIES","Choose a community photo library.");H(296,32,24,185,"SCROLL","Drag to move through libraries.");H(250,217,70,23,"REFRESH","Check for updates when the cooldown permits. X also refreshes.");H(0,217,80,23,"SETTINGS","Open Social Feed Settings.");}
 else if(ctx==36){H(156,28,140,189,"PHOTOS","Browse photos in this library.");H(8,28,145,189,"PHOTO DETAILS","View the selected photo and its details.");H(297,4,17,16,"FILTER","Choose favorites, liked or commented photos, and sort the entire album; missing atlas files may need downloading.");H(0,217,81,23,"UPLOAD","Open the local photo picker to submit a photo. B returns to the library list.");H(258,218,62,22,"RESET","Reset the photo view.");}
 else if(ctx>=100){H(18,16,37,37,"WALLPAPERS","Choose the Home wallpaper and its settings.");H(67,16,37,37,"SOUND","Toggle the Home sound option.");H(116,16,32,37,"INBOX","Read community messages and rewards. Pending software updates can also be opened from the light inside Inbox.");H(164,109,136,80,"APPLICATIONS","Choose a Home application. Disabled items are not yet available.");H(27,74,18,42,"PAGES","Change Home application category.");H(280,0,40,60,"SOCIAL FEED","Pull the ribbon to open the community feed.");}
 else if(ctx>=90&&ctx<100){
#ifdef WPU_NATIVE_AVAILABLE
 if(wpu_modal){H(75,47,170,175,"WALLPAPER POPUP","Choose a preset or read the local wallpaper status. B returns to settings.");}else{H(24,67,136,41,"WALLPAPER","Browse available wallpapers without changing the active one.");H(21,128,70,27,"SETTINGS","Open settings for the selected wallpaper without loading it.");H(91,128,70,27,"LOAD","Activate the selected wallpaper, if unlocked.");H(104,40,37,21,"BATTERY","Normal uses the configured rates. Smart adjusts runtime quality and cadence to prioritize the bottom screen. Saver uses the wallpaper's configured Saver FPS.");H(21,177,66,22,"LOGO","Show or hide the logo across all wallpapers.");H(90,177,72,22,"FRAME","Show or hide the top screen frame. Clipped wallpapers expand when it is hidden.");H(21,201,137,22,"FPS","Shows bottom-screen frame cadence and completed top-screen wallpaper updates. Always visible in this popup.");if(sw_menu>1){H(173,32,31,32,"PRESETS",sw_menu==10?"Save or apply a preset for the selected biome, including shared journey and weather preferences. FPS preferences and hidden scene placement are excluded.":"Save, apply or delete a named preset for this wallpaper.");H(206,32,30,32,"UNDO","Restore the preceding setting change.");H(238,32,30,32,"REDO","Restore the next setting change.");H(270,32,32,32,"COMPACT","Hide slider bars to fit more settings in the list.");H(267,11,16,19,"STATUS","Shows the local wallpaper status. Online download checks are not available yet.");static char titles[48][80],bodies[48][192];for(int i=wpu_first();i<wpu_end();i++){if(!wpu_visibleRow(i))continue;int y=(int)fmaxf(87,87+wpu_offset(i)-wpu_scroll),b=(int)fminf(195,87+wpu_offset(i)-wpu_scroll+wpu_height(i));if(b<=y)continue;wpu_uiLine(i,titles[i]);char*colon=strchr(titles[i],':');if(colon)*colon=0;const char *desc=wpu_helpForRow(i);snprintf(bodies[i],sizeof bodies[i],"%s",desc);H(178,y,112,b-y,titles[i],bodies[i]);}H(177,197,114,25,"PAGES","Browse wallpaper setting groups.");}}
#else
 H(8,26,304,190,"WALLPAPER SETTINGS","Select a wallpaper or adjust the current wallpaper's parameters.");
#endif
 }
 else if(ctx>=70&&ctx<90){H(8,30,304,185,"GALLERY SETTINGS","Adjust the current gallery preference.");}
 else if(ctx==50||ctx==51){
 H(8,23,41,101,"VOLUME","Tap a level to adjust playback loudness, from 100 to 200 percent. The original audio is unchanged."); H(150,0,135,24,"DATE","Shows the video capture month and year.");H(285,0,35,24,"VIDEO COUNT","Shows which video is selected out of the video library.");
 H(68,31,120,22,"RESOLUTION","Tap or press X to cycle playback resolution. Lower resolution reduces decoding work.");H(188,31,64,22,"FILE INFO","Displays the video file type and size if enabled in Video Player Settings.");
 H(75,59,57,57,"LEFT WHEEL","Rotate clockwise to advance and counterclockwise to rewind. Tap without dragging to step back one frame. L also steps backward while paused; hold L to repeat.");
 H(187,59,57,57,"RIGHT WHEEL","Rotate to scrub through the video. Tap without dragging to step forward one frame. R also steps forward while paused; hold R to repeat.");
 H(144,56,32,32,"PREVIOUS VIDEO","Open the previous eligible video. ZL also works on New 3DS.");
 H(144,88,32,32,"NEXT VIDEO","Open the next eligible video. ZR also works on New 3DS.");
 H(264,34,56,28,"CAPTURE","Frame export is not available in this build.");
 H(264,62,56,30,"EDIT","Video editing is not available in this build.");
 H(267,96,53,29,"FPS / MS","FPS measures playback speed; MS measures frame decoding time. Hide both in Video Player Settings.");H(34,140,259,25,"TIMELINE","Drag the marker to seek through the video. Release to display the selected frame. D-Pad Left/Right seeks backward/forward 20 frames.");
 H(44,168,35,28,"ELAPSED TIME","Shows the current playback position.");H(241,168,50,28,"DURATION","Shows the total video length.");
 H(80,166,160,56,"PLAY / PAUSE","Start or pause playback. Press A to do the same.");
 H(0,216,79,24,"SETTINGS","Open Video Player Settings.");H(80,216,174,24,"VIEW","Circle Pad adjusts convergence and zoom.");H(254,216,66,24,"RESET","Restore the default convergence and zoom.");
 }
 else if(ctx==35){
#ifdef SL_SOCIAL_CACHE_UI
 if(ss99_page==1){H(40,37,248,37,"OFFLINE ATLAS","When viewed saves pages as opened. First atlas preloads page one; All atlases preloads every page in selected recent galleries.");H(40,79,248,37,"RECENT GALLERIES","Choose how many recent galleries to pre-cache, from three to all twenty catalog slots.");H(40,120,248,37,"PHOTO CACHE","Choose how many full photos to retain. Atlas prefetch does not download full photos.");H(40,160,120,22,"APPLY CACHE","Save preferences and start prefetching verified atlases while idle.");H(23,102,16,36,"PAGES","Tap a dot or press L/R to change settings pages.");return;}
#endif
 if(sls_sceneSettings){const char*labels[]={"Dust Amount","Dust Opacity","Blow Speed","Room Depth","Dust Idle Speed","Autoload"};const char*body[]={"Number of drifting dust particles. Higher values require more rendering. Select an arrow with Left/Right, then press A to adjust the count.","Controls how visible the dust particles are. Select an arrow with Left/Right, then press A to adjust opacity.","Controls how strongly blowing into the microphone moves the dust. Select an arrow with Left/Right, then press A to adjust the speed.","Controls the depth of the filmstrip scene. Select an arrow with Left/Right, then press A to adjust the depth.","Controls how fast dust drifts when the microphone is idle. Select an arrow with Left/Right, then press A to adjust the speed.","Automatically loads the full photo after the selection stays still for three seconds. Off requires A or tapping the selected photo. Select an arrow and press A, or tap an arrow to toggle."};for(int i=0;i<6;i++)H(40+(i%2)*130,42+(i/2)*52,122,46,labels[i],body[i]);H(28,193,90,16,"BACK","Return to Social Feed Settings. B also returns.");}else{H(30,47,258,47,"NICKNAME","Edit your public nickname with the pencil or A. The number after # is the registered Community ID and is not editable.");H(30,97,165,45,"PHOTO CACHE","Choose how many downloaded photos to retain, or keep favorites only. Left/Right selects an arrow; A changes and saves the policy. Tap an arrow or drag the track and release to apply.");H(30,141,171,32,"STORAGE","Saved shows actual cached photos and bytes. Target estimates the storage for the chosen cache policy.");H(23,93,16,36,"PAGES","Tap a dot or press L/R to change settings pages.");}}
 else if(ctx==41){H(216,56,29,34,"FAVORITES","Show photos you marked as favorites on this device. Tap again to clear the selection.");H(245,56,29,34,"COMMENTED","Show photos you have commented on.");H(274,56,29,34,"LIKED","Show photos you have liked.");H(172,92,138,43,"SORT BY","Newest or oldest publication order, most likes, or most public comments. Sort applies to the current server page. Comment totals require the updated server. Use the arrows or tap the track.");H(165,137,73,32,"CLEAR","Reset the draft to all photos, newest first. Apply to confirm.");H(238,137,73,32,"APPLY","Apply the selected filter and sort. B cancels unapplied changes.");}
 else if(ctx>=42&&ctx<=44){H(36,33,248,177,"OPTIONS","Adjust the current option or return with B.");}
 #undef H
}
/* Physical shortcut pages, kept separate from touch-target help. */
static const char *gh_controls(int ctx,int p,int *count){*count=1;
 if(ctx>=20&&ctx<=24){static const char* pages[]={"D-pad: focus controls. A: adjust or activate. L/R: change editor page. B: exit. Y: export.","Circle Pad left/right: convergence. Up/down: zoom. C-stick: pan; page 4: V-Align. Hold A + D-pad: move selected pad.","X: grid. L+X: ghost. L+SELECT: compare original. L+SELECT+X: reset convergence. SELECT: Help."};*count=3;return pages[p];}
 if(ctx==65)return "A: confirm. B: decline. SELECT: Help.";
 if(ctx==64){static const char*pages[]={"D-pad: browse. A: open options. L/R: page. B: back. L+Y: QR share.","Circle Pad left/right: convergence. Up/down: zoom. 3D slider: stereo preview. SELECT: Help."};*count=2;return pages[p];}
 if(ctx>=100)return "D-pad: select an application or top button. A: activate. L/R: change category. C-stick: wallpaper motion. L+SELECT: advanced wallpaper options. L+R while Help floats: replay Welcome.";
 if(ctx==50){static const char*pages[]={"A: play or pause. B: return. L/R: step one frame while paused. D-pad left/right: seek one second.","X: change resolution. Y: change CPU mode on New 3DS. ZL/ZR: previous or next video.","Circle Pad left/right: convergence. Up/down: zoom. 3D slider: stereo. SELECT: Help."};*count=3;return pages[clampStep(p,0,2)];}
 if(ctx>=51&&ctx<=53)return "L/R: change page. D-pad up/down: focus; left/right: adjust. A: activate. B: back. SELECT: Help.";
 if(ctx==37){static const char*pages[]={"D-pad: browse libraries. A: open library. L/R: skip two items. B: return Home. X: refresh.","Circle Pad left/right: convergence. Up/down: zoom. 3D slider: stereo preview. SELECT: Help."};*count=2;return pages[p];}
 if(ctx==36){static const char*pages[]={"D-pad: browse photos. A: load selected photo. L/R: skip a row. X/Y: next/previous server page if available. B: back.","Circle Pad left/right: convergence. Up/down: zoom. 3D slider: stereo preview. SELECT: Help."};*count=2;return pages[p];}
 if(ctx==35)return "Up/down: focus. Left/right: select arrow. A: activate or apply. X: apply cache. L/R or Y: change page. B: back.";
 if(ctx==41)return "D-pad: move focus between filters, sort arrows and buttons. A: activate. B: cancel. SELECT: Help.";
 if(ctx>=90&&ctx<100)return "D-pad up/down: select a setting. Left/right: browse wallpapers or adjust a setting. A: activate. L/R: setting groups. Hold A and L/R: undo/redo. X: battery or presets. Y: load or compact. B: back. SELECT: Help.";
 if(ctx==1)return "B: close QR sharing. Use the touch buttons to stop/resume or choose transfer formats. SELECT: Help.";
 if(ctx>=70&&ctx<=76){static const char*pages[]={"L/R: change page. D-pad up/down: focus. Left/right: adjust. A: activate. B: back. SELECT: Help.","Maintenance: hold A + right to fill the swipe track. Release at the end to apply. Unlock: hold A + directions, then confirm; X clears input. Y removes an unlocked lock after reading Help."};*count=ctx==74||ctx==75?2:1;return pages[p];}
 if(ctx==31||ctx==32||ctx==33)return "D-pad: focus controls. A: activate. X: refresh messages or comments. B: close or return. SELECT: Help.";
 if(ctx==13||ctx==14)return "D-pad: focus controls. A: activate. L/R: previous/next page. B: close. SELECT: Help.";
 return "D-pad: navigate available controls. A: activate selected control. B: back or cancel. SELECT: Help.";
}
typedef struct {int lo,hi;const char *title;int n;const char *sub[6],*body[6];} GHChoice;
static const GHChoice gh_choices[]={
{70,75,"Zoom Steps",3,{"On","Off","Unlimited"},{"Snap to three zoom stops.","Snap to two zoom stops.","Allow continuous zoom."}},
{70,75,"JPEG Save",4,{"Left","Right","Both","OFF"},{"Save the left eye as a standalone JPEG.","Save the right eye as a standalone JPEG when stereo is available.","Save separate JPEGs for both eyes.","Do not save standalone JPEG files."}},
{70,75,"MPO Save",3,{"3DS","Standard","OFF"},{sle_mpoHelp3DS,sle_mpoHelpStandard,"Do not save an MPO."}},
{70,75,"Preview Loading",2,{"Keep Previous","Thumbnail"},{"Keep the previous photo visible until the new preview is ready.","Display a temporary thumbnail while the full preview loads."}},
{70,75,"Save Time",2,{"Current","Original"},{"Use the current export time.","Preserve the original capture time when available."}},
{70,75,"Photo Label",2,{"Date/Time","Filename"},{"Display the original capture date and time.","Show the original filename instead."}},
{70,75,"Date Format",2,{"MM/DD","DD/MM"},{"Show month before day.","Show day before month."}},
{70,75,"Time Format",2,{"12h","24h"},{"Display the hour using the 12-hour clock.","Display the hour using the 24-hour clock."}},
{70,75,"Show Album Year",2,{"No","Yes"},{"Hide the year on album date boxes.","Display the year on album date boxes."}},
{70,75,"Album Side",2,{"Right","Left"},{"Place the date label on the right.","Place the date label on the left."}},
{70,75,"Album Start",2,{"Natural","Left"},{"Start the next album in the next available cell.","Start each album in the leftmost column."}},
{70,75,"Feather Crop",2,{"No","Yes"},{"Do not feather the cropped export.","Apply feathered edges to the cropped export."}},
{70,75,"Heart Swing",2,{"Narrow","Wide"},{"Limit the heart swing to a narrower range.","Allow a wider swing when dragging the heart."}},
{70,75,"Drag/Flick",3,{"Slow","Fast","Turbo"},{"Use slower gallery scroll movement.","Use faster gallery scroll movement.","Use the fastest gallery scroll movement."}},
{70,75,"3D Reveal",4,{"Off","Concave","Ripple","Slide"},{"Switch to stereo without an animated reveal.","Reveal the stereo photo with a concave animation.","Reveal stereo with a ripple animation.","Slide from the 2D preview into stereo."}},
{70,75,"Play",3,{"On Load","3D Appears","Never"},{"Play the reveal when the stereo preview loads.","Play when stereo becomes visible.","Only play the reveal using the manual preview button."}},
{70,75,"Warp",3,{"Full","Smooth","Eco"},{"Use the full-quality reveal warp.","Use the smoother performance-oriented warp.","Reduce reveal rendering work."}},
{70,75,"Borders",2,{"Black","Gradient"},{"Use black margins around the preview.","Use a gradient derived from the photo colors."}},
{70,75,"Thumbnail Cache",5,{"Recent 100 (Atlas)","Recent 100 (Thumb)","All (Atlas)","All (Thumb)","Disabled"},{"Keep up to 100 recent thumbnails in shared texture pages.","Keep up to 100 recent individual thumbnail files.","Cache all eligible photos into shared texture pages.","Cache all eligible photos as individual thumbnail files.","Disable the persistent thumbnail cache. Swipe fully right to apply any choice."}},
{70,75,"Gallery Mode",2,{"Favorites","Hidden"},{"Use the normal gallery with favorite markers.","Browse hidden media. This does not encrypt the original files."}},
{70,75,"Show Hidden in Favorites",2,{"No","Yes"},{"Exclude hidden media from Favorites.","Allow hidden media to appear in Favorites."}},
{51,52,"Default Resolution",4,{"Auto","Full","Half","Quarter"},{"Full on New 3DS and Half on Old 3DS.","Decode at original resolution.","Decode at half width and height.","Decode at quarter width and height."}},
{51,52,"Gallery Preview",3,{"Full","Half","Quarter"},{"Decode gallery video previews at full resolution.","Decode gallery video previews at half width and height.","Decode gallery video previews at quarter width and height."}},
{51,52,"File Info",3,{"None","Type","Type & Size"},{"Hide file information.","Display the video file type.","Display the file type and size."}},
{51,52,"Aspect Ratio",6,{"Original","4:3","16:9","3:2","1:1","21:9"},{"Use the original video proportions.","Crop the view to 4:3 without stretching the video.","Crop the view to 16:9 without stretching the video.","Crop the view to 3:2 without stretching the video.","Crop the view to 1:1 without stretching the video.","Crop the view to 21:9 without stretching the video."}},
{51,52,"Show FPS",2,{"OFF","ON"},{"Hide FPS and decode-time counters.","Show FPS and decode-time counters."}},
{51,52,"Repeat",4,{"Off","Same","All","Shuffle All"},{"Stop when the video ends.","Play the same video again.","Continue through eligible videos in order.","Select another eligible video in a shuffled order."}},
{51,52,"Scrub Wheel",3,{"Slow","Normal","Fast"},{"Move 10 frames per turn.","Move 20 frames per turn.","Move 30 frames per turn."}},
{70,75,"Crop",3,{"Black bars","Flush","Smear"},{"Keep uncovered margins black.","Crop to the shared image area.","Extend edge pixels into the margins."}},
{70,75,"Edges",4,{"All","L/R","Up/Down","None"},{"Feather all four edges.","Feather the side edges.","Feather the top and bottom edges.","Do not feather image edges."}},
{51,52,"Crop",2,{"No","Yes"},{"Keep the video margins.","Zoom slightly to cover convergence margins."}},
{51,52,"Edges",4,{"Off","All","Left/Right","Top/Bottom"},{"Do not feather the video edges.","Feather all four edges.","Feather the side edges.","Feather the top and bottom edges."}},
{51,52,"Zoom Steps",3,{"3","2","Smooth"},{"Snap to fit, fill and overscan.","Snap to fit and fill.","Allow continuous zoom."}},
};
static const GHChoice *gh_choice(void){if(!gh_title)return NULL;for(unsigned i=0;i<sizeof(gh_choices)/sizeof(*gh_choices);i++){const GHChoice*c=gh_choices+i;if(gh_context>=c->lo&&gh_context<=c->hi&&!strcmp(gh_title,c->title))return c;}return NULL;}
static const char *gh_text(int *pages,const char **sub){*sub=NULL;*pages=1;if(gh_state==5)return gh_controls(gh_context,gh_page,pages);if(gh_id>=0){*pages=sle_helpCount(gh_id);*sub=sle_helpSubtitle(gh_id,gh_page);return sle_helpText(gh_id,gh_page);}const GHChoice*c=gh_choice();if(c){*pages=c->n+1;if(gh_page==0){*sub=c->title;return gh_body?gh_body:gh_self;}int p=clampStep(gh_page-1,0,c->n-1);*sub=c->sub[p];return c->body[p];}return gh_body?gh_body:gh_self;}
static SLEHelpLayout gh_layout(void){int pages;const char*sub;const char*b=gh_text(&pages,&sub);return sle_helpLayout(b,sub,gh_state==5?-1:gh_ax,gh_ay,gh_state==5?214:150);}
static void gh_open(int id,const char*t,const char*b,int x,int y,bool guide){gh_id=id;gh_title=t;gh_body=b;gh_ax=x;gh_ay=y;gh_page=0;gh_focus=210;gh_pressed=-1;gh_state=guide?5:4;gh_touch=gh_a=false;}
static bool gh_fixedHelp(int ctx){return (ctx>=20&&ctx<=24)
#ifdef VPS_NATIVE_AVAILABLE
 ||(ctx==51||ctx==52)
#endif
#ifdef SGS_NATIVE_AVAILABLE
 ||(ctx>=70&&ctx<=75)
#endif
 ;}
static int gh_fixedX(int ctx){
#ifdef VPS_NATIVE_AVAILABLE
 if(ctx==51||ctx==52)return 130;
#endif
#ifdef SGS_NATIVE_AVAILABLE
 if(ctx>=70&&ctx<=75)return sgs_fixedX();
#endif
 return 147;}
static bool gh_fixedFocused(int ctx){
#ifdef VPS_NATIVE_AVAILABLE
 if(ctx==51||ctx==52)return vps_focus==VPS_HELP;
#endif
#ifdef SGS_NATIVE_AVAILABLE
 if(ctx>=70&&ctx<=75)return sgs_fixedFocus();
#endif
 return sle_focus==SE_HELP+100;}
static bool gh_prepare(int ctx){if(!sle_load())return false;
#ifdef SLF_NATIVE_NETWORK
 slc_loadArt();
#ifdef SL_HELP_GLYPH_METRICS
 slc_loadFont();
#endif
#endif
 gh_context=ctx;return true;}
static void gh_summon(int ctx){if(!gh_prepare(ctx))return;
 gh_state=1;gh_x=160;gh_y=263;gh_originX=160;gh_originY=150;gh_vx=gh_vy=gh_angle=0;gh_pvy=0;gh_py=300;gh_phase=0;}
static void gh_grab(bool touch){gh_state=2;gh_touch=touch;gh_px=gh_x;gh_py=gh_fixedHelp(gh_context)?300:gh_y;gh_pvy=0;gh_vx=gh_vy=0;gh_originX=gh_x;gh_originY=gh_y;}
static bool gh_grabFixed(int ctx,bool touch){if(!gh_prepare(ctx))return false;gh_x=gh_fixedX(ctx);gh_y=44;gh_angle=0;gh_grab(touch);return true;}
static void gh_move(float x,float y,float dt){float vx=(x-gh_x)/fmaxf(dt,.012f),vy=(y-gh_y)/fmaxf(dt,.012f);gh_vx=.35f*gh_vx+.65f*fmaxf(-850,fminf(850,vx));gh_vy=.35f*gh_vy+.65f*fmaxf(-850,fminf(850,vy));gh_x=x;gh_y=y;gh_angle=fmaxf(-.65f,fminf(.65f,gh_vx*.002f+gh_vy*.0005f));}
static void gh_release(void){gh_touch=false;gh_a=false;gh_register(gh_context);int x=roundf(gh_x),y=roundf(gh_y);if(hypotf(x-gh_originX,y-gh_originY)<17){gh_open(-1,"HELP",gh_fixedHelp(gh_context)?sle_helpText(SE_HELP,0):gh_self,x,y,false);return;}for(int i=gh_n-1;i>=0;i--){SLHelpTarget*t=gh_targets+i;if(x>=t->x&&x<t->x+t->w&&y>=t->y&&y<t->y+t->h){gh_open(t->id,t->id>=0?sle_title(t->id):t->title,t->body,x,y,false);return;}}gh_state=3;}
static void gh_consume(u32*d,u32*h,u32*u,u32 m){*d&=~m;*h&=~m;*u&=~m;}
static void gh_input(u32*d,u32*h,u32*u){u64 now=osGetTime();float dt=gh_clock?fminf(.05f,(now-gh_clock)*.001f):.016f;gh_clock=now;int ctx=gh_screen();
 if(gh_state&&ctx!=gh_context){gh_state=0;gh_touch=gh_a=false;gh_py=300;}
 bool fixed=gh_fixedHelp(ctx);
#ifdef SGS_NATIVE_AVAILABLE
 bool readUnlock=gh_state==4&&ctx==75&&gh_title&&!strcmp(gh_title,"Unlock");
#endif
 if(!gh_state&&fixed){bool a=(*d&KEY_A)&&gh_fixedFocused(ctx),t=false;touchPosition pos={0};if(*d&KEY_TOUCH){hidTouchRead(&pos);t=pos.px>=gh_fixedX(ctx)-15&&pos.px<gh_fixedX(ctx)+15&&pos.py>=29&&pos.py<60;}if((a||t)&&gh_grabFixed(ctx,t)){gh_a=a;gh_consume(d,h,u,t?KEY_TOUCH:KEY_A);}}
 if((*d&KEY_SELECT)&&(*h&KEY_L)&&!gh_state)gh_legacy=true;
 if(gh_legacy){if(*u&KEY_SELECT)gh_legacy=false;sle_globalHelpMoving=false;return;}
 if(*d&KEY_SELECT){gh_select=true;gh_selectDrag=false;gh_selectAt=now;if(!gh_state){if(fixed){gh_prepare(ctx);}else{gh_summon(ctx);gh_selectDrag=true;}}}
 if(gh_select&&(*h&KEY_SELECT)&&!gh_selectDrag&&((now-gh_selectAt>=220)||(*h&(KEY_DUP|KEY_DDOWN|KEY_DLEFT|KEY_DRIGHT)))){
  if(gh_state==1){gh_grab(false);gh_selectDrag=true;}else if(!gh_state&&fixed&&gh_grabFixed(ctx,false))gh_selectDrag=true;
 }
 if(gh_state==2&&gh_select&&(*h&KEY_SELECT)&&!gh_touch&&!gh_a){int dx=!!(*h&KEY_DRIGHT)-!!(*h&KEY_DLEFT),dy=!!(*h&KEY_DDOWN)-!!(*h&KEY_DUP);gh_move(fmaxf(0,fminf(319,gh_x+dx*180*dt)),fmaxf(0,fminf(239,gh_y+dy*180*dt)),dt);}
 if((*u&KEY_SELECT)&&gh_select){if(gh_state==2&&!gh_touch&&!gh_a)gh_release();else if(!gh_selectDrag&&(gh_state==1||(!gh_state&&fixed&&gh_prepare(ctx))))gh_open(-1,"PHYSICAL CONTROLS",NULL,-1,-1,true);else if(gh_state>=4&&!gh_selectDrag)gh_state=0;gh_select=false;}
 gh_consume(d,h,u,KEY_SELECT);
 if(gh_state==1){gh_phase+=dt;gh_x=160+40*sinf(gh_phase*.7f);gh_y+=(150+18*sinf(gh_phase*1.4f)-gh_y)*fminf(1,dt*5);if(*d&KEY_A){gh_a=true;gh_grab(false);gh_consume(d,h,u,KEY_A);}else if(*d&KEY_TOUCH){touchPosition t;hidTouchRead(&t);if(hypotf(t.px-gh_x,t.py-gh_y)<21){gh_grab(true);gh_consume(d,h,u,KEY_TOUCH);}}}
 if(gh_state==2){if(gh_touch&&(*h&KEY_TOUCH)){touchPosition t;hidTouchRead(&t);gh_move(t.px,t.py,dt);}if(gh_a&&(*h&KEY_A)){int dx=!!(*h&KEY_DRIGHT)-!!(*h&KEY_DLEFT),dy=!!(*h&KEY_DDOWN)-!!(*h&KEY_DUP);gh_move(fmaxf(0,fminf(319,gh_x+dx*180*dt)),fmaxf(0,fminf(239,gh_y+dy*180*dt)),dt);}if((gh_touch&&(*u&KEY_TOUCH))||(gh_a&&(*u&KEY_A)))gh_release();*d=*h=*u=0;}
 else if(gh_state==3){gh_vy+=1300*dt;gh_vx*=powf(.993f,dt*60);gh_x+=gh_vx*dt;gh_y+=gh_vy*dt;gh_angle+=dt*(gh_vx*.008f+2);if(gh_y>260||gh_y< -40||gh_x< -40||gh_x>360)gh_state=0;}
 else if(gh_state>=4){int pages;const char*sub;gh_text(&pages,&sub);SLEHelpLayout a=gh_layout();if(*d&KEY_B)gh_state=0;else{if((*d&KEY_L)&&gh_page>0)gh_page--;if((*d&KEY_R)&&gh_page+1<pages)gh_page++;if(*d&(KEY_DUP|KEY_DLEFT|KEY_DDOWN|KEY_DRIGHT)){int dir=*d&(KEY_DUP|KEY_DLEFT)?-1:1;for(int i=0;i<3;i++){gh_focus=210+(gh_focus-210+dir+3)%3;if(gh_focus==210||(gh_focus==211&&gh_page>0)||(gh_focus==212&&gh_page+1<pages))break;}}if(*d&KEY_A)gh_pressed=gh_focus;if(*d&KEY_TOUCH){touchPosition t;hidTouchRead(&t);gh_pressed=sle_helpPanelHit(&a,t.px,t.py);if(gh_pressed>=210)gh_focus=gh_pressed;}if(*h&KEY_TOUCH){touchPosition t;hidTouchRead(&t);if(sle_helpPanelHit(&a,t.px,t.py)!=gh_pressed)gh_pressed=-1;}if(*u&(KEY_A|KEY_TOUCH)){if(gh_pressed==210)gh_state=0;else if(gh_pressed==211&&gh_page>0)gh_page--;else if(gh_pressed==212&&gh_page+1<pages)gh_page++;gh_pressed=-1;}}*d=*h=*u=0;}
 if(gh_py<270){gh_pvy+=1300*dt;gh_py+=gh_pvy*dt;}
 sle_globalHelpMoving=fixed&&gh_context==ctx&&(gh_state==2||gh_state==3);
#ifdef SGS_NATIVE_AVAILABLE
 if(readUnlock&&gh_state==0)sgs_helpRead=true;
#endif
}
/* C2D_Prepare can restore depth testing; override only after the final
 * scene switch. This overlay is painter-ordered, not depth-ordered. */
static void gh_draw(void){if(!gh_state&&gh_py>=270)return;if(!sle_ready)return;C2D_Flush();C2D_Prepare();C2D_SceneBegin(bottomTarget);C3D_SetScissor(GPU_SCISSOR_DISABLE,0,0,0,0);C3D_DepthTest(false,GPU_ALWAYS,GPU_WRITE_COLOR);
 if(gh_py<270)sle_sprite(SLE_SETTINGSPLATTER,gh_px-13.5f,gh_py-13,.98f);
 if(gh_state==1)sle_sprite(SLE_SETTINGSPLATTER,gh_x-13.5f,gh_y-13,.98f);
 if(gh_state==2){gh_register(gh_context);for(int i=0;i<gh_n;i++){SLHelpTarget*t=gh_targets+i;sle_dashed(t->x,t->y,t->w,t->h);}sle_dashed(gh_originX-16,gh_originY-16,32,32);}
 if(gh_state>0&&gh_state<=3)sle_spritePart(SLE_SETTINGSICONS,30,0,30,32,gh_x-15+((gh_context>=20&&gh_context<=24)?0:gh_fixedHelp(gh_context)?3:2),gh_y-16+((gh_context>=20&&gh_context<=24)?0:4),.999f,1,gh_angle);
 if(gh_state>=4){int pages;const char*sub;gh_text(&pages,&sub);SLEHelpLayout a=gh_layout();int save=sle_pressed;sle_pressed=gh_pressed;sle_helpPanel(&a,gh_state==5?"PHYSICAL CONTROLS":gh_title?gh_title:"HELP",sub,gh_page,pages,gh_focus,gh_state!=5);sle_pressed=save;}
 C2D_Flush();C3D_SetScissor(GPU_SCISSOR_DISABLE,0,0,0,0);
}
