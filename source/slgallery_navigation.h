/* Gallery visibility, paging, scrollbar and density.
 * Internal implementation: include from main.c in dependency order. */
static void ensureVisible(void) {
    int n = visibleCount();
    if (selectedCell < first) first = (selectedCell / cols[density]) * cols[density];
    if (selectedCell >= first + n) first = (selectedCell / cols[density] - rows[density] + 1) * cols[density];
    if (first < 0) first = 0;
}
static void pageMove(int direction) {
    if (!photoCount) return;
    int n = visibleCount();
    int maxFirst = cellCount > n ? cellCount - n : 0;
    int target = first + direction * n;
    if (target < 0) target = 0;
    if (target > maxFirst) target = maxFirst;
    first = target;
    selectCell(first, direction);
    idleFrames = 0;
    ensureVisible();
    gallerySyncScroll();
}

static void scrollToTouch(int x) {
    if (!photoCount) return;
    int n = visibleCount();
    int maxFirst = cellCount > n ? cellCount - n : 0;
    int clamped = x < 79 ? 79 : x > 241 ? 241 : x;
    int target = maxFirst ? (clamped - 79) * maxFirst / 162 : 0;
    /* Align to columns for consistent row boundaries. */
    int c = cols[density];
    first = (target / c) * c;
    if (first > maxFirst) first = maxFirst;
    selectCell(first, 1);
    idleFrames = 0;
    gallerySyncScroll();
}

static void changeDensity(int d) {
    int next=density+d;
    if(next<0)next=0;
    if(next>2)next=2;
    if(next==density)return;
    int keepPhoto=selected;
    density=next;
    rebuildCells(); /* Reflow date blocks for the new column count. */
    for(int i=0;i<cellCount;i++){
        if(galleryCells[i]==keepPhoto){selectedCell=i;selected=keepPhoto;break;}
    }
    first=(selectedCell/cols[density])*cols[density];
    ensureVisible();
    gallerySyncScroll();
    clearThumbs(); /* Cell indexes change when date blocks wrap. */
}
/* Cache edit and StereoLab export badges once per gallery scan, never during
   rendering. SD stat/access calls inside drawBottom caused major frame stalls. */
