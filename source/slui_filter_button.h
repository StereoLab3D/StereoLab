#pragma once
/* Both filter dialogs use the original gallery button strip and the same
 * system-font scale, baseline, color and state mapping. */
static void slui_filterButton(int x,int y,bool apply,bool focus,bool pressed){
    drawUiCrop(7,(pressed?3:focus?1:0)*75,0,70,30,x,y,.984f);
    printTextZ(apply?"APPLY":"CLEAR",x+(apply?23:20),y+9,.989f,.36f,pressed?white:dark);
}
