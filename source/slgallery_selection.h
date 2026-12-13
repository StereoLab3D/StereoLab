/* Gallery cell mapping and selection.
 * Internal implementation: include from main.c in dependency order. */
static void rebuildCells(void) {
    cellCount = 0;
    char previous[11] = "";
    for (int i = 0; i < photoCount && cellCount + 2 <= MAX_CELLS; ++i) {
        char date[11] = "UNKNOWN";
        if (photos[i].hasDate) {
            memcpy(date, photos[i].timestamp, 10);
            date[10] = 0;
        }
        if(!filterMatch(i))continue;
        if (strcmp(previous, date)) {
            if(albumStartLeft) {
                while(cellCount%cols[density] && cellCount+2<=MAX_CELLS)
                    galleryCells[cellCount++]=-2; /* Empty cells before left-aligned album. */
            } else if(cellCount%cols[density]==cols[density]-1 && cellCount+3<=MAX_CELLS) {
                galleryCells[cellCount++]=-2; /* Original last-column wrap. */
            }
            galleryCells[cellCount] = -1;
            snprintf(dividerDates[cellCount], sizeof(dividerDates[cellCount]), "%s", date);
            cellCount++;
            snprintf(previous, sizeof(previous), "%s", date);
        }
        galleryCells[cellCount++] = i;
    }
    selected = 0;
    selectedCell = 0;
    for(int c=0;c<cellCount;c++)if(galleryCells[c]>=0){selectedCell=c;selected=galleryCells[c];break;}
    first = 0;
}

static int nearestPhotoCell(int cell, int direction) {
    if (!photoCount || cellCount<=0) return -1;
    if (cell < 0) cell = 0;
    if (cell >= cellCount) cell = cellCount - 1;
    if (galleryCells[cell] >= 0) return cell;
    int next = cell + (direction < 0 ? -1 : 1);
    if (next >= 0 && next < cellCount && galleryCells[next] >= 0) return next;
    next = cell + (direction < 0 ? 1 : -1);
    if (next >= 0 && next < cellCount && galleryCells[next] >= 0) return next;
    return -1;
}

static void selectCell(int cell, int direction) {
    int target = nearestPhotoCell(cell, direction);
    if (target < 0) return;
    selectedCell = target;
    if(selected!=galleryCells[target]){previewSelectionFrames=0;touchQuickPreview=false;}
    selected = galleryCells[target];
    if(uploadPicker||!thumbnailPriorityMode){
        galleryPreviewRequest=selected;
        prefer3D = photos[selected].hasMpo && (uploadPicker||photos[selected].mode3D);
    }
}


