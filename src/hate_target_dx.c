#include "fm1.h"
#include "hate_target_dx.h"
#include "hate_target_bass.h"
#include <string.h>

#ifndef FM1_AUDIO_DATA
#define FM1_AUDIO_DATA
#endif

#define DX_EVENT_QUEUE_SIZE 32u
#define DX_EVENT_QUEUE_MASK 31u
#define DX_PARAM_QUEUE_SIZE 8u
#define DX_PARAM_QUEUE_MASK 7u
#define DX_MAX_PHASE_STEP 944892805u /* 0.22 * 2^32 at 44.1 kHz */

typedef struct {
    uint8_t kind, note, velocity, accent;
} dx_event;

typedef struct {
    uint32_t phase[6], increment[6], age;
    uint16_t envelope[6], velocity_gain;
    int16_t feedback_prev;
    uint8_t note, gate, active;
} dx_voice;

static const int16_t dx_sine_table[256] FM1_AUDIO_DATA = {
    0, 804, 1608, 2410, 3212, 4011, 4808, 5602, 6393, 7179, 7962, 8739, 9512, 10278, 11039, 11793,
    12539, 13279, 14010, 14732, 15446, 16151, 16846, 17530, 18204, 18868, 19519, 20159, 20787, 21403, 22005, 22594,
    23170, 23731, 24279, 24811, 25329, 25832, 26319, 26790, 27245, 27683, 28105, 28510, 28898, 29268, 29621, 29956,
    30273, 30571, 30852, 31113, 31356, 31580, 31785, 31971, 32137, 32285, 32412, 32521, 32609, 32678, 32728, 32757,
    32767, 32757, 32728, 32678, 32609, 32521, 32412, 32285, 32137, 31971, 31785, 31580, 31356, 31113, 30852, 30571,
    30273, 29956, 29621, 29268, 28898, 28510, 28105, 27683, 27245, 26790, 26319, 25832, 25329, 24811, 24279, 23731,
    23170, 22594, 22005, 21403, 20787, 20159, 19519, 18868, 18204, 17530, 16846, 16151, 15446, 14732, 14010, 13279,
    12539, 11793, 11039, 10278, 9512, 8739, 7962, 7179, 6393, 5602, 4808, 4011, 3212, 2410, 1608, 804,
    0, -804, -1608, -2410, -3212, -4011, -4808, -5602, -6393, -7179, -7962, -8739, -9512, -10278, -11039, -11793,
    -12539, -13279, -14010, -14732, -15446, -16151, -16846, -17530, -18204, -18868, -19519, -20159, -20787, -21403, -22005, -22594,
    -23170, -23731, -24279, -24811, -25329, -25832, -26319, -26790, -27245, -27683, -28105, -28510, -28898, -29268, -29621, -29956,
    -30273, -30571, -30852, -31113, -31356, -31580, -31785, -31971, -32137, -32285, -32412, -32521, -32609, -32678, -32728, -32757,
    -32767, -32757, -32728, -32678, -32609, -32521, -32412, -32285, -32137, -31971, -31785, -31580, -31356, -31113, -30852, -30571,
    -30273, -29956, -29621, -29268, -28898, -28510, -28105, -27683, -27245, -26790, -26319, -25832, -25329, -24811, -24279, -23731,
    -23170, -22594, -22005, -21403, -20787, -20159, -19519, -18868, -18204, -17530, -16846, -16151, -15446, -14732, -14010, -13279,
    -12539, -11793, -11039, -10278, -9512, -8739, -7962, -7179, -6393, -5602, -4808, -4011, -3212, -2410, -1608, -804
};

/* Each mask lists the higher-numbered operators modulating that operator.
   Carriers are summed and normalized; the eight topologies are a compact
   starting set, not a claim of full DX7 algorithm compatibility. */
static const uint8_t dx_mod_mask[8][6] FM1_AUDIO_DATA = {
    {0x02u,0x04u,0x08u,0x10u,0x20u,0x00u},
    {0x02u,0x04u,0x00u,0x10u,0x20u,0x00u},
    {0x02u,0x00u,0x08u,0x00u,0x20u,0x00u},
    {0x02u,0x04u,0x08u,0x10u,0x20u,0x00u},
    {0x02u,0x00u,0x08u,0x10u,0x20u,0x00u},
    {0x02u,0x00u,0x08u,0x00u,0x20u,0x00u},
    {0x3eu,0x00u,0x00u,0x00u,0x00u,0x00u},
    {0x00u,0x00u,0x00u,0x00u,0x00u,0x00u}
};
static const uint8_t dx_carrier_mask[8] FM1_AUDIO_DATA =
    {0x01u,0x09u,0x15u,0x21u,0x05u,0x35u,0x01u,0x3fu};
static const uint8_t dx_carrier_count[8] FM1_AUDIO_DATA =
    {1u,2u,3u,2u,2u,4u,1u,6u};

static volatile dx_event dx_events[DX_EVENT_QUEUE_SIZE];
static volatile uint8_t dx_event_head, dx_event_tail;
static volatile hate_target_dx_params dx_param_events[DX_PARAM_QUEUE_SIZE];
static volatile uint8_t dx_param_head, dx_param_tail;
static dx_voice dx_voices[HATE_TARGET_DX_VOICES];
static hate_target_dx_params dx_params;
static uint16_t dx_ratio_q8[6], dx_op_level_q15[6], dx_mod_index_q15[6];
static uint16_t dx_attack_step, dx_decay_step, dx_sustain_q15;
static uint16_t dx_release_step, dx_feedback_q15, dx_level_q15;
static uint16_t dx_pan_left_q15, dx_pan_right_q15;
static uint32_t dx_age;
static volatile uint8_t dx_muted;
static volatile uint8_t dx_peak_level;

static FM1_AUDIO_CODE uint32_t dx_clamp_increment(uint32_t value)
{
    if (value > DX_MAX_PHASE_STEP) value = DX_MAX_PHASE_STEP;
    if (value == 0u) value = 1u;
    return value;
}

static inline __attribute__((always_inline)) uint16_t dx_sqrt_u32(uint32_t value)
{
    uint32_t remainder=value,root=0u,bit=1u<<30;
    while(bit>remainder)bit>>=2;
    while(bit) {
        if(remainder>=root+bit) { remainder-=root+bit; root=(root>>1)+bit; }
        else root>>=1;
        bit>>=2;
    }
    return (uint16_t)root;
}

static FM1_AUDIO_CODE void dx_derive_params(void)
{
    for (unsigned op=0;op<6u;op++) {
        dx_ratio_q8[op] = (uint16_t)(128u +
            ((uint32_t)dx_params.ratio[op] * 384u) / 127u);
        dx_op_level_q15[op] = (uint16_t)(((uint32_t)dx_params.op_level[op] *
            32767u) / 127u);
        dx_mod_index_q15[op] = (uint16_t)(((uint32_t)dx_params.mod_index[op] *
            8192u) / 127u);
    }
    dx_attack_step = (uint16_t)(1u + (uint32_t)(127u-dx_params.attack)*4u);
    dx_decay_step = (uint16_t)(1u + (uint32_t)dx_params.decay*2u);
    dx_sustain_q15 = (uint16_t)(((uint32_t)dx_params.sustain*32767u)/127u);
    dx_release_step = (uint16_t)(1u + (uint32_t)dx_params.release*2u);
    dx_feedback_q15 = (uint16_t)((uint32_t)dx_params.feedback*128u);
    dx_level_q15 = (uint16_t)(((uint32_t)dx_params.level*32767u)/127u);
    dx_pan_left_q15 = dx_sqrt_u32((((uint32_t)(127u-dx_params.pan)*32767u)/127u)*32767u);
    dx_pan_right_q15 = dx_sqrt_u32((((uint32_t)dx_params.pan*32767u)/127u)*32767u);
}

void hate_target_dx_init(void)
{
    memset(dx_voices,0,sizeof(dx_voices));
    dx_event_head=dx_event_tail=0u;
    dx_param_head=dx_param_tail=0u;
    dx_age=0u;
    dx_muted=0u;
    dx_peak_level=0u;
    dx_params.algorithm=2u;
    dx_params.feedback=24u;
    dx_params.attack=12u;
    dx_params.decay=55u;
    dx_params.sustain=72u;
    dx_params.release=10u;
    dx_params.level=88u;
    dx_params.pan=64u;
    {
        static const uint8_t ratio[6]={42u,42u,84u,42u,42u,84u};
        static const uint8_t level[6]={127u,96u,96u,90u,90u,90u};
        static const uint8_t index[6]={36u,28u,30u,24u,20u,16u};
        for(unsigned op=0;op<6u;op++) {
            dx_params.ratio[op]=ratio[op];
            dx_params.op_level[op]=level[op];
            dx_params.mod_index[op]=index[op];
        }
    }
    dx_derive_params();
}

int hate_target_dx_post_note_on(uint8_t note,uint8_t velocity,uint8_t accent)
{
    uint8_t head=dx_event_head, next=(uint8_t)((head+1u)&DX_EVENT_QUEUE_MASK);
    if(note>127u||velocity==0u||velocity>127u||accent>1u)return -1;
    if(next==dx_event_tail)return -2;
    dx_events[head].kind=1u;
    dx_events[head].note=note;
    dx_events[head].velocity=velocity;
    dx_events[head].accent=accent;
    dx_event_head=next;
    return 0;
}

int hate_target_dx_post_note_off(uint8_t note)
{
    uint8_t head=dx_event_head, next=(uint8_t)((head+1u)&DX_EVENT_QUEUE_MASK);
    if(note>127u)return -1;
    if(next==dx_event_tail)return -2;
    dx_events[head].kind=2u;
    dx_events[head].note=note;
    dx_events[head].velocity=0u;
    dx_events[head].accent=0u;
    dx_event_head=next;
    return 0;
}

int hate_target_dx_post_params(const hate_target_dx_params *p)
{
    uint8_t head,next;
    if(!p||p->algorithm>7u||p->feedback>127u||p->attack>127u||
       p->decay>127u||p->sustain>127u||p->release>127u||p->level>127u||
       p->pan>127u)
        return -1;
    for(unsigned op=0;op<6u;op++)
        if(p->ratio[op]>127u||p->op_level[op]>127u||p->mod_index[op]>127u)
            return -1;
    head=dx_param_head; next=(uint8_t)((head+1u)&DX_PARAM_QUEUE_MASK);
    if(next==dx_param_tail)return -2;
    dx_param_events[head].algorithm=p->algorithm;
    dx_param_events[head].feedback=p->feedback;
    dx_param_events[head].attack=p->attack;
    dx_param_events[head].decay=p->decay;
    dx_param_events[head].sustain=p->sustain;
    dx_param_events[head].release=p->release;
    dx_param_events[head].level=p->level;
    dx_param_events[head].pan=p->pan;
    for(unsigned op=0;op<6u;op++) {
        dx_param_events[head].ratio[op]=p->ratio[op];
        dx_param_events[head].op_level[op]=p->op_level[op];
        dx_param_events[head].mod_index[op]=p->mod_index[op];
    }
    dx_param_head=next;
    return 0;
}

void hate_target_dx_set_muted(uint8_t muted)
{
    dx_muted=muted?1u:0u;
}

static FM1_AUDIO_CODE dx_voice *dx_allocate_voice(uint8_t note)
{
    dx_voice *oldest=&dx_voices[0];
    for(unsigned i=0;i<HATE_TARGET_DX_VOICES;i++) {
        if(dx_voices[i].active&&dx_voices[i].note==note)return &dx_voices[i];
        if(!dx_voices[i].active)return &dx_voices[i];
        if(dx_voices[i].age<oldest->age)oldest=&dx_voices[i];
    }
    return oldest;
}

static FM1_AUDIO_CODE void dx_start_note(uint8_t note,uint8_t velocity,uint8_t accent)
{
    dx_voice *v=dx_allocate_voice(note);
    uint32_t base=hate_target_pitch_increment[note];
    v->note=note; v->gate=1u; v->active=1u; v->age=++dx_age;
    v->feedback_prev=0;
    v->velocity_gain=(uint16_t)(((uint32_t)velocity*32767u)/127u);
    if(accent) {
        uint32_t gain=((uint32_t)v->velocity_gain*36864u)>>15;
        v->velocity_gain=(uint16_t)(gain>32767u?32767u:gain);
    }
    for(unsigned op=0;op<6u;op++) {
        v->phase[op]=0u;
        v->increment[op]=dx_clamp_increment((base>>8)*dx_ratio_q8[op]);
        v->envelope[op]=0u;
    }
}

static FM1_AUDIO_CODE void dx_apply_queues(uint8_t running)
{
    uint8_t tail=dx_param_tail,head=dx_param_head;
    while(tail!=head) {
        dx_params.algorithm=dx_param_events[tail].algorithm;
        dx_params.feedback=dx_param_events[tail].feedback;
        dx_params.attack=dx_param_events[tail].attack;
        dx_params.decay=dx_param_events[tail].decay;
        dx_params.sustain=dx_param_events[tail].sustain;
        dx_params.release=dx_param_events[tail].release;
        dx_params.level=dx_param_events[tail].level;
        dx_params.pan=dx_param_events[tail].pan;
        for(unsigned op=0;op<6u;op++) {
            dx_params.ratio[op]=dx_param_events[tail].ratio[op];
            dx_params.op_level[op]=dx_param_events[tail].op_level[op];
            dx_params.mod_index[op]=dx_param_events[tail].mod_index[op];
        }
        dx_derive_params();
        tail=(uint8_t)((tail+1u)&DX_PARAM_QUEUE_MASK);
    }
    dx_param_tail=tail;

    if(dx_muted) {
        dx_event_tail=dx_event_head;
        for(unsigned i=0;i<HATE_TARGET_DX_VOICES;i++) {
            dx_voices[i].active=0u; dx_voices[i].gate=0u;
            dx_voices[i].feedback_prev=0;
            for(unsigned op=0;op<6u;op++)dx_voices[i].envelope[op]=0u;
        }
        return;
    }
    if(!running) {
        dx_event_tail=dx_event_head;
        for(unsigned i=0;i<HATE_TARGET_DX_VOICES;i++)
            if(dx_voices[i].active)dx_voices[i].gate=0u;
        return;
    }

    tail=dx_event_tail; head=dx_event_head;
    while(tail!=head) {
        uint8_t kind=dx_events[tail].kind;
        uint8_t note=dx_events[tail].note;
        uint8_t velocity=dx_events[tail].velocity;
        uint8_t accent=dx_events[tail].accent;
        tail=(uint8_t)((tail+1u)&DX_EVENT_QUEUE_MASK);
        if(kind==1u)dx_start_note(note,velocity,accent);
        else if(kind==2u) {
            for(unsigned i=0;i<HATE_TARGET_DX_VOICES;i++)
                if(dx_voices[i].active&&dx_voices[i].note==note)
                    dx_voices[i].gate=0u;
        }
    }
    dx_event_tail=tail;
}

static inline __attribute__((always_inline)) int32_t dx_clip16(int32_t x)
{
    if(x>32767)return 32767;
    if(x< -32768)return -32768;
    return x;
}

static inline __attribute__((always_inline)) int32_t dx_operator_sample(
    dx_voice *v,unsigned op,int32_t modulation)
{
    int32_t mod=dx_clip16(modulation);
    int32_t phase_mod_q15=(mod*(int32_t)dx_mod_index_q15[op])>>13;
    uint32_t phase=v->phase[op]+(uint32_t)(phase_mod_q15*65536);
    int32_t sample=dx_sine_table[phase>>24];
    v->phase[op]+=v->increment[op];

    if(v->gate) {
        if(v->envelope[op]<32767u) {
            uint32_t e=(uint32_t)v->envelope[op]+dx_attack_step;
            v->envelope[op]=(uint16_t)(e>32767u?32767u:e);
        } else if(v->envelope[op]>dx_sustain_q15) {
            int32_t e=(int32_t)v->envelope[op]-dx_decay_step;
            v->envelope[op]=(uint16_t)(e<(int32_t)dx_sustain_q15?
                dx_sustain_q15:e);
        }
    } else if(v->envelope[op]>dx_release_step) {
        v->envelope[op]=(uint16_t)(v->envelope[op]-dx_release_step);
    } else {
        v->envelope[op]=0u;
    }
    sample=(sample*(int32_t)v->envelope[op])>>15;
    sample=(sample*(int32_t)dx_op_level_q15[op])>>15;
    return sample;
}

static inline __attribute__((always_inline)) int32_t dx_render_voice(dx_voice *v)
{
    int32_t op_sample[6]={0,0,0,0,0,0};
    uint8_t mask=dx_carrier_mask[dx_params.algorithm];
    uint8_t carriers=dx_carrier_count[dx_params.algorithm];
    int32_t sum=0;
    for(int op=5;op>=0;--op) {
        int32_t modulation=0;
        uint8_t sources=dx_mod_mask[dx_params.algorithm][op];
        for(unsigned src=(unsigned)op+1u;src<6u;src++)
            if(sources&(uint8_t)(1u<<src))modulation+=op_sample[src];
        if(op==5&&dx_feedback_q15)
            modulation+=(v->feedback_prev*(int32_t)dx_feedback_q15)>>15;
        op_sample[op]=dx_operator_sample(v,(unsigned)op,modulation);
        if(op==5)v->feedback_prev=(int16_t)op_sample[op];
        if(mask&(uint8_t)(1u<<op))sum+=op_sample[op];
    }
    if(carriers)sum/=(int32_t)carriers;
    sum=(sum*(int32_t)dx_level_q15)>>15;
    sum=(sum*(int32_t)v->velocity_gain)>>15;
    {
        uint8_t silent=1u;
        if(v->gate)silent=0u;
        else for(unsigned op=0;op<6u;op++)
            if(v->envelope[op])silent=0u;
        if(silent)v->active=0u;
    }
    return dx_clip16(sum);
}

FM1_AUDIO_CODE int hate_target_dx_render(int32_t *stereo_q23,unsigned frames,
                                          uint8_t running)
{
    uint32_t block_peak=0u;
    if(!stereo_q23||frames>HATE_TARGET_DX_MAX_FRAMES)return -1;
    dx_apply_queues(running);
    for(unsigned frame=0;frame<frames;frame++) {
        int32_t mix=0;
        unsigned active=0;
        for(unsigned voice=0;voice<HATE_TARGET_DX_VOICES;voice++) {
            if(dx_voices[voice].active) {
                mix+=dx_render_voice(&dx_voices[voice]);
                if(dx_voices[voice].active)active++;
            }
        }
        if(active>1u)mix/=(int32_t)active;
        {
            int32_t sample=dx_clip16(mix);
            int32_t left_sample=(sample*(int32_t)dx_pan_left_q15)>>15;
            int32_t right_sample=(sample*(int32_t)dx_pan_right_q15)>>15;
            uint32_t left_peak=(uint32_t)(left_sample<0?-left_sample:left_sample)<<8;
            uint32_t right_peak=(uint32_t)(right_sample<0?-right_sample:right_sample)<<8;
            int32_t left=stereo_q23[frame*2u]+left_sample*256;
            if(left_peak>block_peak)block_peak=left_peak;
            if(right_peak>block_peak)block_peak=right_peak;
            int32_t right=stereo_q23[frame*2u+1u]+right_sample*256;
            if(left>8388607)left=8388607;
            if(left< -8388608)left=-8388608;
            if(right>8388607)right=8388607;
            if(right< -8388608)right=-8388608;
            stereo_q23[frame*2u]=left;
            stereo_q23[frame*2u+1u]=right;
        }
    }
    {
        uint8_t level=(uint8_t)(block_peak>>16);
        if(level>dx_peak_level)dx_peak_level=level;
        else if(dx_peak_level)dx_peak_level--;
    }
    return 0;
}

uint8_t hate_target_dx_peak_level(void)
{
    return dx_peak_level;
}

uint8_t hate_target_dx_active_voices(void)
{
    uint8_t count=0u;
    for(unsigned i=0;i<HATE_TARGET_DX_VOICES;i++)
        if(dx_voices[i].active)count++;
    return count;
}
