#ifndef SL_DPAD_REPEAT_H
#define SL_DPAD_REPEAT_H
#define SL_DPAD_MASK (KEY_DUP|KEY_DDOWN|KEY_DLEFT|KEY_DRIGHT)
typedef struct {u32 key;u64 next;} SLDpadRepeat;
static u32 slDpadRepeat(SLDpadRepeat *r,u32 down,u32 held,u64 now){
 u32 fresh=down&SL_DPAD_MASK,keys=held&SL_DPAD_MASK;
 if(fresh){r->key=(fresh&KEY_DUP)?KEY_DUP:(fresh&KEY_DDOWN)?KEY_DDOWN:(fresh&KEY_DLEFT)?KEY_DLEFT:KEY_DRIGHT;r->next=now+280;return r->key;}
 if(!(keys&r->key)){r->key=(keys&KEY_DUP)?KEY_DUP:(keys&KEY_DDOWN)?KEY_DDOWN:(keys&KEY_DLEFT)?KEY_DLEFT:(keys&KEY_DRIGHT)?KEY_DRIGHT:0;r->next=now+280;return r->key;}
 if(r->key&&now>=r->next){r->next=now+85;return r->key;}return 0;
}
#endif
