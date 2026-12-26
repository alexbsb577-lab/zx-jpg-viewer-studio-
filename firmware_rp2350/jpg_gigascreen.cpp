#include <cmath>
#include "pico/time.h"
#include "devices/storage/storage.h"
// SPDX-License-Identifier: MIT
#include "machine/protocol/jpg_gigascreen.h"
#include <cstring>
#include "hardware/watchdog.h"

namespace machine::protocol::jpg {
namespace {

struct Rgb { uint8_t r, g, b; };
constexpr Rgb kZxPal[16] = {
    {0,0,0},{0,0,192},{192,0,0},{192,0,192},{0,192,0},{0,192,192},{192,192,0},{192,192,192},
    {0,0,0},{0,0,255},{255,0,0},{255,0,255},{0,255,0},{0,255,255},{255,255,0},{255,255,255}
};

bool s_pal_ready = false; uint8_t s_err = 0;


struct HuffTable { uint8_t bits[17], huffval[256]; int32_t mincode[17], maxcode[17], valptr[17]; };
struct CompInfo { uint8_t id, h_samp, v_samp, q_idx, dc_tbl, ac_tbl; int16_t dc_pred; };
struct JpegDecoderState {
    const uint8_t* data; uint32_t size, pos, bit_buf;
    uint8_t bit_cnt, num_comp, max_h, max_v;
    uint16_t width, height, restart_interval;
    CompInfo comp[3]; uint16_t quant[4][64];
    HuffTable dc_huff[2], ac_huff[2];
    int16_t block[64]; uint8_t mcu_y[4][64], mcu_cb[64], mcu_cr[64];
};
constexpr uint8_t kZigZag[64] = {
    0,1,8,16,9,2,3,10,17,24,32,25,18,11,4,5,12,19,26,33,40,48,41,34,27,20,13,6,7,14,21,28,
    35,42,49,56,57,50,43,36,29,22,15,23,30,37,44,51,58,59,52,45,38,31,39,46,53,60,61,54,47,55,62,63
};
void build_huff_table(HuffTable& ht) {
    int32_t p = 0, code = 0;
    for (int i = 1; i <= 16; ++i) {
        if (!ht.bits[i]) ht.maxcode[i] = -1;
        else { ht.valptr[i] = p; ht.mincode[i] = code; p += ht.bits[i]; code += ht.bits[i]; ht.maxcode[i] = code - 1; }
        code <<= 1;
    }
}
uint8_t next_byte_entropy(JpegDecoderState& st) {
    if (st.pos >= st.size) return 0;
    uint8_t b = st.data[st.pos++];
    if (b == 0xFFu) {
        while (st.pos < st.size && st.data[st.pos] == 0xFFu) ++st.pos;
        if (st.pos < st.size) {
            const uint8_t m = st.data[st.pos];
            if (m == 0x00u) ++st.pos;
            else if (m >= 0xD0u && m <= 0xD7u) { ++st.pos; st.bit_cnt = 0; st.bit_buf = 0; for (int c = 0; c < 3; ++c) st.comp[c].dc_pred = 0; return next_byte_entropy(st); }
        }
    }
    return b;
}
int32_t get_bits(JpegDecoderState& st, uint8_t n) {
    while (st.bit_cnt < n) { st.bit_buf = (st.bit_buf << 8) | next_byte_entropy(st); st.bit_cnt = static_cast<uint8_t>(st.bit_cnt + 8u); }
    st.bit_cnt = static_cast<uint8_t>(st.bit_cnt - n);
    return static_cast<int32_t>((st.bit_buf >> st.bit_cnt) & ((1u << n) - 1u));
}
int32_t receive_extend(JpegDecoderState& st, uint8_t n) {
    if (!n) return 0;
    int32_t v = get_bits(st, n);
    return (v < (1 << (n - 1))) ? (v + (-(1 << n)) + 1) : v;
}
uint8_t decode_huff(JpegDecoderState& st, const HuffTable& ht) {
    int32_t code = 0;
    for (int i = 1; i <= 16; ++i) {
        code = (code << 1) | get_bits(st, 1);
        if (ht.maxcode[i] >= 0 && code <= ht.maxcode[i]) return ht.huffval[(ht.valptr[i] + (code - ht.mincode[i])) & 0xFF];
    }
    return 0;
}
uint8_t clamp_u8(int32_t v) { return v < 0 ? 0u : (v > 255 ? 255u : static_cast<uint8_t>(v)); }
void idct_8x8(int16_t* blk, uint8_t* out) {
    int32_t tmp[64];
    for (int x = 0; x < 8; ++x) {
        const int32_t s0=blk[x], s1=blk[8+x], s2=blk[16+x], s3=blk[24+x], s4=blk[32+x], s5=blk[40+x], s6=blk[48+x], s7=blk[56+x];
        if (!s1 && !s2 && !s3 && !s4 && !s5 && !s6 && !s7) {
            const int32_t dc = s0 << 2;
            tmp[x]=dc; tmp[8+x]=dc; tmp[16+x]=dc; tmp[24+x]=dc; tmp[32+x]=dc; tmp[40+x]=dc; tmp[48+x]=dc; tmp[56+x]=dc;
            continue;
        }
        const int32_t p1 = (s2 + s6) * 2217;
        const int32_t t2 = p1 + s6 * -7567;
        const int32_t t3 = p1 + s2 * 3135;
        const int32_t t0 = (s0 + s4) << 12;
        const int32_t t1 = (s0 - s4) << 12;
        const int32_t x0 = t0 + t3 + 512;
        const int32_t x3 = t0 - t3 + 512;
        const int32_t x1 = t1 + t2 + 512;
        const int32_t x2 = t1 - t2 + 512;

        int32_t o0 = s7, o1 = s5, o2 = s3, o3 = s1;
        const int32_t p3 = o0 + o2;
        const int32_t p4 = o1 + o3;
        const int32_t p5 = (p3 + p4) * 4816;
        const int32_t op1 = (o0 + o3) * -3685;
        const int32_t op2 = (o1 + o2) * -10497;
        o0 = o0 * 1223 + op1 + p3 * -8034 + p5;
        o1 = o1 * 8410 + op2 + p4 * -1597 + p5;
        o2 = o2 * 12586 + op2 + p3 * -8034 + p5;
        o3 = o3 * 6149 + op1 + p4 * -1597 + p5;

        tmp[x]    = (x0 + o3) >> 10; tmp[56+x] = (x0 - o3) >> 10;
        tmp[8+x]  = (x1 + o2) >> 10; tmp[48+x] = (x1 - o2) >> 10;
        tmp[16+x] = (x2 + o1) >> 10; tmp[40+x] = (x2 - o1) >> 10;
        tmp[24+x] = (x3 + o0) >> 10; tmp[32+x] = (x3 - o0) >> 10;
    }
    for (int y = 0; y < 8; ++y) {
        const int32_t* r = &tmp[y * 8];
        const int32_t p1 = (r[2] + r[6]) * 2217;
        const int32_t t2 = p1 + r[6] * -7567;
        const int32_t t3 = p1 + r[2] * 3135;
        const int32_t t0 = (r[0] + r[4]) << 12;
        const int32_t t1 = (r[0] - r[4]) << 12;
        const int32_t x0 = t0 + t3 + 65536;
        const int32_t x3 = t0 - t3 + 65536;
        const int32_t x1 = t1 + t2 + 65536;
        const int32_t x2 = t1 - t2 + 65536;

        int32_t o0 = r[7], o1 = r[5], o2 = r[3], o3 = r[1];
        const int32_t p3 = o0 + o2;
        const int32_t p4 = o1 + o3;
        const int32_t p5 = (p3 + p4) * 4816;
        const int32_t op1 = (o0 + o3) * -3685;
        const int32_t op2 = (o1 + o2) * -10497;
        o0 = o0 * 1223 + op1 + p3 * -8034 + p5;
        o1 = o1 * 8410 + op2 + p4 * -1597 + p5;
        o2 = o2 * 12586 + op2 + p3 * -8034 + p5;
        o3 = o3 * 6149 + op1 + p4 * -1597 + p5;

        out[y*8+0] = clamp_u8(((x0 + o3) >> 17) + 128); out[y*8+7] = clamp_u8(((x0 - o3) >> 17) + 128);
        out[y*8+1] = clamp_u8(((x1 + o2) >> 17) + 128); out[y*8+6] = clamp_u8(((x1 - o2) >> 17) + 128);
        out[y*8+2] = clamp_u8(((x2 + o1) >> 17) + 128); out[y*8+5] = clamp_u8(((x2 - o1) >> 17) + 128);
        out[y*8+3] = clamp_u8(((x3 + o0) >> 17) + 128); out[y*8+4] = clamp_u8(((x3 - o0) >> 17) + 128);
    }
}
void decode_block(JpegDecoderState& st, int c_idx, uint8_t* out_8x8) {
    CompInfo& ci=st.comp[c_idx]; std::memset(st.block,0,sizeof(st.block));
    const uint8_t dc_sym=decode_huff(st,st.dc_huff[ci.dc_tbl]);
    ci.dc_pred=static_cast<int16_t>(ci.dc_pred+receive_extend(st,dc_sym&0x0Fu));
    st.block[0]=static_cast<int16_t>(ci.dc_pred*st.quant[ci.q_idx][0]);
    for(int k=1;k<64;){ const uint8_t rs=decode_huff(st,st.ac_huff[ci.ac_tbl]); if(!rs) break; const uint8_t run=rs>>4,sz=rs&0x0Fu; if(!sz){ if(run==15){k+=16;continue;} break; } k+=run; if(k>=64) break; st.block[kZigZag[k]]=static_cast<int16_t>(receive_extend(st,sz)*st.quant[ci.q_idx][k]); ++k; }
    idct_8x8(st.block,out_8x8);
}
bool decode_baseline_jpeg(JpegDecoderState& st, uint8_t* rgb_out, uint16_t& out_w, uint16_t& out_h) {
    if(st.size<4||st.data[0]!=0xFFu||st.data[1]!=0xD8u){s_err=0x23;return false;}
    st.pos=2; bool sos=false;
    while(st.pos+4<=st.size && !sos){
        if(st.data[st.pos++]!=0xFFu) continue;
        while(st.pos<st.size && st.data[st.pos]==0xFFu) ++st.pos;
        if(st.pos>=st.size) break;
        const uint8_t m=st.data[st.pos++];
        if(m==0xD9u) return false;
        if(m==0x01u||(m>=0xD0u&&m<=0xD7u)) continue;
        const uint16_t len=static_cast<uint16_t>((st.data[st.pos]<<8)|st.data[st.pos+1]); if(len<2||st.pos+len>st.size) return false;
        const uint32_t end=st.pos+len; st.pos+=2;
        if(m==0xDBu){ while(st.pos<end){ const uint8_t info=st.data[st.pos++],id=info&0x0Fu; if(id>=4) return false; for(int i=0;i<64&&st.pos<end;++i){ if(info>>4){st.quant[id][i]=static_cast<uint16_t>((st.data[st.pos]<<8)|st.data[st.pos+1]);st.pos+=2;}else st.quant[id][i]=st.data[st.pos++]; } } }
        else if(m==0xC2u){s_err=0x24;return false;} else if(m==0xC0u){ st.pos++; st.height=static_cast<uint16_t>((st.data[st.pos]<<8)|st.data[st.pos+1]); st.width=static_cast<uint16_t>((st.data[st.pos+2]<<8)|st.data[st.pos+3]); st.num_comp=st.data[st.pos+4]; st.pos+=5; if(!st.width||!st.height||(st.num_comp!=1&&st.num_comp!=3)){s_err=0x27;return false;} st.max_h=1;st.max_v=1; for(uint8_t c=0;c<st.num_comp;++c){ st.comp[c].id=st.data[st.pos++]; uint8_t hv=st.data[st.pos++]; st.comp[c].h_samp=hv>>4; st.comp[c].v_samp=hv&0x0Fu; st.comp[c].q_idx=st.data[st.pos++]; if(st.comp[c].h_samp>st.max_h)st.max_h=st.comp[c].h_samp; if(st.comp[c].v_samp>st.max_v)st.max_v=st.comp[c].v_samp; } }
        else if(m==0xC4u){ while(st.pos<end){ const uint8_t tt=st.data[st.pos++],tc=tt>>4,th=tt&0x0Fu; if(th>=4||tc>=2){s_err=0x26;return false;} HuffTable& ht=(tc==0)?st.dc_huff[th]:st.ac_huff[th]; uint32_t tot=0; for(int i=1;i<=16;++i){ht.bits[i]=st.data[st.pos++];tot+=ht.bits[i];} for(uint32_t i=0;i<tot&&st.pos<end;++i)ht.huffval[i]=st.data[st.pos++]; build_huff_table(ht); } }
        else if(m==0xDDu){ st.restart_interval=static_cast<uint16_t>((st.data[st.pos]<<8)|st.data[st.pos+1]); }
        else if(m==0xDAu){ const uint8_t ns=st.data[st.pos++]; for(uint8_t i=0;i<ns;++i){ uint8_t cid=st.data[st.pos++],td=st.data[st.pos++]; for(uint8_t c=0;c<st.num_comp;++c)if(st.comp[c].id==cid){st.comp[c].dc_tbl=td>>4;st.comp[c].ac_tbl=td&0x0Fu;} } sos=true; }
        st.pos=end;
    }
    if(!sos){s_err=0x25;return false;}
    uint8_t sh = 0u;
    while (((static_cast<uint32_t>(st.width) >> sh) * (static_cast<uint32_t>(st.height) >> sh) * 3u) > kPsramRgbMaxBytes && sh < 3u) ++sh;
    out_w = static_cast<uint16_t>(st.width >> sh);
    out_h = static_cast<uint16_t>(st.height >> sh);
    if (!out_w) out_w = 1u;
    if (!out_h) out_h = 1u;

    const uint32_t mw = st.max_h * 8u, mch = st.max_v * 8u, mxc = (st.width + mw - 1u) / mw, myc = (st.height + mch - 1u) / mch;
    const uint32_t step = 1u << sh;
    st.bit_buf = 0; st.bit_cnt = 0; for (int c = 0; c < 3; ++c) st.comp[c].dc_pred = 0; uint32_t mc = 0;
    for (uint32_t my = 0; my < myc; ++my) {
        watchdog_update();
        for (uint32_t mx = 0; mx < mxc; ++mx) {
            if (st.restart_interval > 0 && mc > 0 && (mc % st.restart_interval) == 0) {
                while (st.pos < st.size && st.data[st.pos] == 0xFFu) { if (st.data[st.pos + 1] >= 0xD0u && st.data[st.pos + 1] <= 0xD7u) { st.pos += 2; break; } ++st.pos; }
                st.bit_cnt = 0; st.bit_buf = 0; for (int c = 0; c < 3; ++c) st.comp[c].dc_pred = 0;
            }
            ++mc;
            if (st.num_comp == 1) {
                decode_block(st, 0, st.mcu_y[0]);
                for (uint32_t py = 0; py < 8u; py += step) {
                    uint32_t gy = (my * 8u + py) >> sh; if (gy >= out_h) continue;
                    for (uint32_t px = 0; px < 8u; px += step) {
                        uint32_t gx = (mx * 8u + px) >> sh; if (gx >= out_w) continue;
                        uint8_t yv = st.mcu_y[0][py * 8u + px]; uint8_t* d = &rgb_out[(gy * out_w + gx) * 3u];
                        d[0] = yv; d[1] = yv; d[2] = yv;
                    }
                }
            } else {
                uint32_t yb = static_cast<uint32_t>(st.comp[0].h_samp) * st.comp[0].v_samp;
                for (uint32_t b = 0; b < yb && b < 4u; ++b) decode_block(st, 0, st.mcu_y[b]);
                decode_block(st, 1, st.mcu_cb); decode_block(st, 2, st.mcu_cr);
                for (uint32_t py = 0; py < mch; py += step) {
                    uint32_t gy = (my * mch + py) >> sh; if (gy >= out_h) continue;
                    for (uint32_t px = 0; px < mw; px += step) {
                        uint32_t gx = (mx * mw + px) >> sh; if (gx >= out_w) continue;
                        uint8_t yv = st.mcu_y[((py >> 3) * st.comp[0].h_samp + (px >> 3)) & 3u][(py & 7u) * 8u + (px & 7u)];
                        uint32_t cx = (px * st.comp[1].h_samp) / st.max_h, cy = (py * st.comp[1].v_samp) / st.max_v;
                        int32_t cb = static_cast<int32_t>(st.mcu_cb[(cy & 7u) * 8u + (cx & 7u)]) - 128;
                        int32_t cr = static_cast<int32_t>(st.mcu_cr[(cy & 7u) * 8u + (cx & 7u)]) - 128;
                        uint8_t* d = &rgb_out[(gy * out_w + gx) * 3u];
                        d[0] = clamp_u8(yv + ((cr * 359) >> 8));
                        d[1] = clamp_u8(yv - ((cb * 88 + cr * 183) >> 8));
                        d[2] = clamp_u8(yv + ((cb * 454) >> 8));
                    }
                }
            }
        }
    }
    return true;
}
inline uint32_t zx_pixel_offset(uint32_t y, uint32_t col) { return ((y&0xC0u)<<5)|((y&0x07u)<<8)|((y&0x38u)<<2)|col; }
inline uint32_t color_dist_sq(int32_t r1, int32_t g1, int32_t b1, Rgb c2) { int32_t dr=r1-c2.r,dg=g1-c2.g,db=b1-c2.b; return static_cast<uint32_t>(dr*dr*3+dg*dg*6+db*db); }
void find_preset_pair(int32_t r, int32_t g, int32_t b, uint8_t br0, uint8_t br1, const Rgb (*mix)[16], uint8_t& c0_out, uint8_t& c1_out, uint32_t& cost_out) {
    const int32_t max_c = (r > g) ? ((r > b) ? r : b) : ((g > b) ? g : b);
    const int32_t min_c = (r < g) ? ((r < b) ? r : b) : ((g < b) ? g : b);
    const bool is_gray  = ((max_c - min_c) < 12);

    uint32_t best = 0xFFFFFFFFu;
    uint8_t b0 = 0, b1 = 0;
    const uint8_t o0 = br0 ? 8u : 0u, o1 = br1 ? 8u : 0u;
    for (uint8_t i = 0; i < 8u; ++i) {
        if (is_gray && i != 0u && i != 7u) continue;
        const uint8_t c0 = o0 + i;
        for (uint8_t j = 0; j < 8u; ++j) {
            if (is_gray && j != 0u && j != 7u) continue;
            if (!is_gray && i != 0u && j != 0u && i != 7u && j != 7u && i != j && ((i ^ j) == 7u)) continue;
            const uint8_t c1 = o1 + j;
            const int32_t er = r - mix[c0][c1].r, eg = g - mix[c0][c1].g, eb = b - mix[c0][c1].b;
            const uint32_t dist = static_cast<uint32_t>(er * er * 3 + eg * eg * 6 + eb * eb);
            const int32_t dr_f = static_cast<int32_t>(kZxPal[c0].r) - static_cast<int32_t>(kZxPal[c1].r);
            const int32_t dg_f = static_cast<int32_t>(kZxPal[c0].g) - static_cast<int32_t>(kZxPal[c1].g);
            const int32_t db_f = static_cast<int32_t>(kZxPal[c0].b) - static_cast<int32_t>(kZxPal[c1].b);
            const uint32_t flick = static_cast<uint32_t>(dr_f * dr_f + dg_f * dg_f + db_f * db_f) >> 3;
            if (dist + flick < best) { best = dist + flick; b0 = c0; b1 = c1; }
        }
    }
    c0_out = b0; c1_out = b1; cost_out = best;
}
void sample_target_256x192(const uint8_t* rgb, uint16_t src_w, uint16_t src_h, const ConvertParams&, uint8_t* dst) {
    const uint32_t target_aspect_num = 256u * static_cast<uint32_t>(src_h);
    const uint32_t target_aspect_den = 192u * static_cast<uint32_t>(src_w);
    uint32_t fw = 256u, fh = 192u, ox = 0u, oy = 0u;
    if (target_aspect_num > target_aspect_den) {
        fw = (192u * static_cast<uint32_t>(src_w)) / static_cast<uint32_t>(src_h);
        if (fw == 0u) fw = 1u;
        if (fw > 256u) fw = 256u;
        ox = (256u - fw) / 2u;
    } else if (target_aspect_num < target_aspect_den) {
        fh = (256u * static_cast<uint32_t>(src_h)) / static_cast<uint32_t>(src_w);
        if (fh == 0u) fh = 1u;
        if (fh > 192u) fh = 192u;
        oy = (192u - fh) / 2u;
    }
    std::memset(dst, 0, kScreenW * kScreenH * 3u);
    for (uint32_t y = 0; y < fh; ++y) {
        watchdog_update();
        const uint32_t y_a = (y * static_cast<uint32_t>(src_h)) / fh;
        uint32_t y_b       = ((y + 1u) * static_cast<uint32_t>(src_h)) / fh;
        if (y_b <= y_a) y_b = y_a + 1u;
        if (y_b > src_h) y_b = src_h;
        uint8_t* row_out = dst + ((oy + y) * kScreenW + ox) * 3u;
        for (uint32_t x = 0; x < fw; ++x) {
            const uint32_t x_a = (x * static_cast<uint32_t>(src_w)) / fw;
            uint32_t x_b       = ((x + 1u) * static_cast<uint32_t>(src_w)) / fw;
            if (x_b <= x_a) x_b = x_a + 1u;
            if (x_b > src_w) x_b = src_w;
            uint32_t sr = 0, sg = 0, sb = 0, cnt = 0;
            for (uint32_t sy = y_a; sy < y_b; ++sy) {
                const uint8_t* p = rgb + (sy * src_w + x_a) * 3u;
                for (uint32_t sx = x_a; sx < x_b; ++sx) {
                    sr += p[0]; sg += p[1]; sb += p[2]; p += 3u; ++cnt;
                }
            }
            if (cnt > 0u) {
                row_out[x * 3u + 0u] = static_cast<uint8_t>(sr / cnt);
                row_out[x * 3u + 1u] = static_cast<uint8_t>(sg / cnt);
                row_out[x * 3u + 2u] = static_cast<uint8_t>(sb / cnt);
            }
        }
    }
}
void quantize_gigascreen_8x1(const uint8_t* img, const Rgb (*s_giga_mix)[16], uint8_t* out_pkt) {
    static constexpr int8_t kBayer8x8[8][8] = {
        {-32,  0,-24,  8,-30,  2,-22, 10},
        { 16,-16, 24, -8, 18,-14, 26, -6},
        {-20, 12,-28,  4,-18, 14,-26,  6},
        { 28, -4, 20,-12, 30, -2, 22,-10},
        {-29,  3,-21, 11,-31,  1,-23,  9},
        { 19,-13, 27, -5, 17,-15, 25, -7},
        {-17, 15,-25,  7,-19, 13,-27,  5},
        { 31, -1, 23, -9, 29, -3, 21,-11}
    };
    auto clamp_u8 = [](int v) -> uint8_t { return static_cast<uint8_t>(v < 0 ? 0 : (v > 255 ? 255 : v)); };

    uint8_t* lut = reinterpret_cast<uint8_t*>(const_cast<Rgb(*)[16]>(s_giga_mix + 16));
    for (int i = 0; i < 256; ++i) {
        double v = std::pow(i / 255.0, 1.0 / 0.95);
        v = (v - 0.5) * 1.35 + 0.5;
        lut[i] = clamp_u8(static_cast<int>(v * 255.0 + 0.5));
    }

    uint8_t *f0p = out_pkt, *f0a = out_pkt + kFramePixelsBytes;
    uint8_t *f1p = out_pkt + kFrameTotalBytes, *f1a = out_pkt + kFrameTotalBytes + kFramePixelsBytes;

    for (uint32_t band = 0; band < 24u; ++band) {
        watchdog_update();
        const uint32_t y0 = band * 8u;
        for (uint32_t col = 0; col < 32u; ++col) {
            uint8_t blk_r[64], blk_g[64], blk_b[64];
            uint32_t lum[64], lmin = 999999u, lmax = 0u, lsum = 0u;
            for (uint32_t dy = 0; dy < 8u; ++dy) {
                for (uint32_t dx = 0; dx < 8u; ++dx) {
                    const uint32_t idx = dy * 8u + dx;
                    const uint8_t* p = img + ((y0 + dy) * kScreenW + col * 8u + dx) * 3u;
                    int r = lut[p[0]], g = lut[p[1]], b = lut[p[2]];
                    const int l0 = (r * 30 + g * 59 + b * 11) / 100;
                    // sat=180%
                    blk_r[idx] = clamp_u8(l0 + ((r - l0) * 83) / 100);
                    blk_g[idx] = clamp_u8(l0 + ((g - l0) * 83) / 100);
                    blk_b[idx] = clamp_u8(l0 + ((b - l0) * 83) / 100);

                    const uint32_t l = static_cast<uint32_t>(blk_r[idx]) * 30u + static_cast<uint32_t>(blk_g[idx]) * 59u + static_cast<uint32_t>(blk_b[idx]) * 11u;
                    lum[idx] = l; lsum += l;
                    if (l < lmin) lmin = l;
                    if (l > lmax) lmax = l;
                }
            }
            const uint32_t contrast = lmax - lmin;
            const uint32_t thr = (contrast > 14000u) ? (lmin + (contrast * 42u) / 100u) : (lsum >> 6);

            uint32_t dr = 0, dg = 0, db = 0, dc = 0, lr = 0, lg = 0, lb = 0, lc = 0;
            for (uint32_t i = 0; i < 64u; ++i) {
                if (lum[i] <= thr) { dr += blk_r[i]; dg += blk_g[i]; db += blk_b[i]; ++dc; }
                else               { lr += blk_r[i]; lg += blk_g[i]; lb += blk_b[i]; ++lc; }
            }
            if (dc) { dr /= dc; dg /= dc; db /= dc; }
            if (lc) { lr /= lc; lg /= lc; lb /= lc; } else { lr = dr; lg = dg; lb = db; }
            if (!dc) { dr = lr; dg = lg; db = lb; }

            // mode=0: прямой выбор лучшей пары для dark и light (cp + ci)
            static constexpr uint8_t kBr[3][2] = { {0u, 0u}, {0u, 1u}, {1u, 1u} };
            uint32_t best_tot = 0xFFFFFFFFu;
            uint8_t br0 = 0, br1 = 0, full_p0 = 0, full_p1 = 0, full_i0 = 0, full_i1 = 0;
            for (uint32_t bm = 0; bm < 3u; ++bm) {
                uint8_t tp0, tp1, ti0, ti1; uint32_t cp = 0, ci = 0;
                find_preset_pair(dr, dg, db, kBr[bm][0], kBr[bm][1], s_giga_mix, tp0, tp1, cp);
                find_preset_pair(lr, lg, lb, kBr[bm][0], kBr[bm][1], s_giga_mix, ti0, ti1, ci);
                if (cp + ci < best_tot) {
                    best_tot = cp + ci;
                    br0 = kBr[bm][0]; br1 = kBr[bm][1];
                    full_p0 = tp0; full_p1 = tp1; full_i0 = ti0; full_i1 = ti1;
                }
            }

            if (full_p0 == full_i0 && full_p1 == full_i1) {
                if ((full_p0 & 7u) > 0u) full_p0 = static_cast<uint8_t>((full_p0 & 8u) | ((full_p0 & 7u) - 1u));
                else if ((full_i1 & 7u) < 7u) full_i1 = static_cast<uint8_t>((full_i1 & 8u) | ((full_i1 & 7u) + 1u));
            }

            const uint32_t aoff = band * 32u + col;
            f0a[aoff] = static_cast<uint8_t>(((br0 << 6) | ((full_p0 & 7u) << 3) | (full_i0 & 7u)) & 0x7Fu);
            f1a[aoff] = static_cast<uint8_t>(((br1 << 6) | ((full_p1 & 7u) << 3) | (full_i1 & 7u)) & 0x7Fu);

            for (uint32_t dy = 0; dy < 8u; ++dy) {
                const uint32_t y = y0 + dy;
                uint8_t b0 = 0, b1 = 0;
                for (uint32_t dx = 0; dx < 8u; ++dx) {
                    const uint32_t idx = dy * 8u + dx;
                    const uint32_t x = col * 8u + dx;
                    // dither=23%
                    const int d = (kBayer8x8[y & 7u][x & 7u] * 26) / 100;
                    const int pr = clamp_u8(static_cast<int>(blk_r[idx]) + d);
                    const int pg = clamp_u8(static_cast<int>(blk_g[idx]) + d);
                    const int pb = clamp_u8(static_cast<int>(blk_b[idx]) + d);

                    uint8_t bm = 0; uint32_t bd = 0xFFFFFFFFu;
                    for (uint8_t m = 0; m < 4u; ++m) {
                        const uint8_t c0 = (m & 1u) ? full_i0 : full_p0;
                        const uint8_t c1 = (m & 2u) ? full_i1 : full_p1;
                        const int er = pr - s_giga_mix[c0][c1].r;
                        const int eg = pg - s_giga_mix[c0][c1].g;
                        const int eb = pb - s_giga_mix[c0][c1].b;
                        const uint32_t dist = static_cast<uint32_t>(er * er * 3 + eg * eg * 6 + eb * eb);
                        if (dist < bd) { bd = dist; bm = m; }
                    }
                    if (bm & 1u) b0 |= static_cast<uint8_t>(0x80u >> dx);
                    if (bm & 2u) b1 |= static_cast<uint8_t>(0x80u >> dx);
                }
                const uint32_t off = zx_pixel_offset(y, col);
                f0p[off] = b0;
                f1p[off] = b1;
            }
        }
    }
}
} // namespace
uint8_t last_error_code(){return s_err;} void init_palette_psram(Rgb (*mix)[16]){  for(int i=0;i<16;++i)for(int j=0;j<16;++j)mix[i][j]=Rgb{static_cast<uint8_t>((kZxPal[i].r+kZxPal[j].r)/2),static_cast<uint8_t>((kZxPal[i].g+kZxPal[j].g)/2),static_cast<uint8_t>((kZxPal[i].b+kZxPal[j].b)/2)}; s_pal_ready=true; }
bool process_jpeg(uint8_t* psram_base, uint32_t raw_size, bool force_decode, const ConvertParams& params){ if(!psram_base||!raw_size){s_err=0x21;return false;} if(raw_size>kPsramRawMaxBytes){s_err=0x22;return false;} auto* const mix = reinterpret_cast<Rgb(*)[16]>(psram_base + kPsramWorkOffset + sizeof(JpegDecoderState) + kScreenW * kScreenH * 3u); init_palette_psram(mix); static uint16_t s_w=0,s_h=0; auto* const dec=reinterpret_cast<JpegDecoderState*>(psram_base+kPsramWorkOffset); if(force_decode||!s_w||!s_h){ std::memset(dec,0,sizeof(JpegDecoderState)); dec->data=psram_base+kPsramRawOffset; dec->size=raw_size; if(!decode_baseline_jpeg(*dec,psram_base+kPsramRgbOffset,s_w,s_h)){s_w=0;s_h=0;return false;} } uint8_t* const tgt=reinterpret_cast<uint8_t*>(dec+1); ConvertParams fit_p = params; fit_p.mode = 0; fit_p.pan_x = 0; fit_p.pan_y = 0; sample_target_256x192(psram_base+kPsramRgbOffset, s_w, s_h, fit_p,tgt);             quantize_gigascreen_8x1(tgt,mix,psram_base+kPsramOutOffset);
    __asm volatile ("dsb sy" ::: "memory");
    volatile uint32_t sink = 0;
    const volatile uint32_t* evict = reinterpret_cast<const volatile uint32_t*>(psram_base + 0x04000000u + kPsramOutOffset);
    for (uint32_t i = 0; i < 4096u; i += 2u) sink += evict[i];
    (void)sink;
    return true; }
bool load_local_jpg_from_fat(uint8_t* psram_base, uint32_t start_cluster, uint32_t file_size, const ConvertParams& params, bool& need_bus_out){ need_bus_out=false; if(!psram_base||start_cluster<2u||!file_size||file_size>kPsramRawMaxBytes){need_bus_out=true;return false;} auto rd16=[](const uint8_t* p)->uint16_t{return uint16_t(p[0])|(uint16_t(p[1])<<8);}; auto rd32=[](const uint8_t* p)->uint32_t{return uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24);}; const devices::hal::Medium media[2]={devices::hal::Medium::Card,devices::hal::Medium::Usb}; uint8_t sec[512]; for(uint32_t mi=0;mi<2u;++mi){ const auto m=media[mi]; if(!devices::storage::storage_tool_read(m,0u,sec))continue; uint32_t bpb=0u; if(sec[0]!=0xEB&&sec[0]!=0xE9){ if(sec[510]==0x55&&sec[511]==0xAA)for(uint32_t p=0;p<4u;++p){const uint8_t* pe=sec+446u+p*16u;if(pe[4]==0x0B||pe[4]==0x0C){bpb=rd32(pe+8u);break;}} if(!bpb||!devices::storage::storage_tool_read(m,bpb,sec))continue; } uint16_t bps=rd16(sec+11u),rsvd=rd16(sec+14u); uint8_t spc=sec[13u],nf=sec[16u]; uint32_t fsz=rd32(sec+36u); if(bps!=512u||!spc||!fsz)continue; uint32_t flba=bpb+rsvd,dlba=flba+uint32_t(nf)*fsz,cl=start_cluster,rem=file_size; uint8_t* dst=psram_base+kPsramRawOffset; bool ok=true; while(rem>0u&&cl>=2u&&cl<0x0FFFFFF8u){ watchdog_update(); uint32_t clba=dlba+(cl-2u)*uint32_t(spc); for(uint32_t s=0;s<spc&&rem>0u;++s){bool rok=false; for(int rt=0;rt<4;++rt){ if(devices::storage::storage_tool_read(m,clba+s,sec)){rok=true;break;} sleep_ms(2); } if(!rok){ok=false;break;} uint32_t ch=rem>=512u?512u:rem; std::memcpy(dst,sec,ch); dst+=ch; rem-=ch;} if(!ok||!rem)break; if(!devices::storage::storage_tool_read(m,flba+(cl*4u)/512u,sec)){ok=false;break;} cl=rd32(sec+(cl*4u)%512u)&0x0FFFFFFFu; } if(ok&&!rem&&file_size>=4u&&psram_base[kPsramRawOffset]==0xFFu&&psram_base[kPsramRawOffset+1u]==0xD8u&&psram_base[kPsramRawOffset+file_size-2u]==0xFFu&&psram_base[kPsramRawOffset+file_size-1u]==0xD9u){ if (!process_jpeg(psram_base,file_size,true,params)) return false; return process_jpeg(psram_base,file_size,false,params); } } need_bus_out=true; return false; }
} // namespace machine::protocol::jpg
