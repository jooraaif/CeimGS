/*
 CeimGS - Stage tile inspection

 Inspect decoded stage tiles and waterfall placement without modifying resources.
 See LEGAL.md for copyright and licensing information.
*/

/* P.02a/c: local-only survey of the original waterfall-bearing scenery.
 * Uses CeimGS's real decoded resources; never changes the game or its assets. */
#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif
#include "resources.h"
#include "water_animation.h"
#include "rastan_updateh_renderer.h"
#include "progression/rastan_checkpoints.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { TILE_BYTES=512, TILE_ROW_BYTES=16, TILE_HEIGHT=32 };

static int read_resource(const char *relative,uint8_t *out,size_t capacity,
                         size_t *size,void *user)
{
    char path[4096];
    int n=snprintf(path,sizeof(path),"%s/%s",(const char *)user,relative);
    if(n<0 || (size_t)n>=sizeof(path))return 0;
    FILE *f=fopen(path,"rb");
    if(!f)return 0;
    size_t got=fread(out,1,capacity,f);
    int ok=!ferror(f) && fgetc(f)==EOF && !ferror(f) && got!=0u;
    if(fclose(f)!=0)ok=0;
    if(ok)*size=got;
    return ok;
}

/* $03:E712 set_row_base: overlapping MAP read selects low seven tile
 * bits; shifted MAP word selects graphics bank. FLG is not an art mask. */
static int tile_offset(const RastanStageRuntime *stage,size_t cell,
                       size_t setSize,size_t *out)
{
    if(cell>=stage->cellCount)return 0;
    const uint32_t address=RASTAN_UPDATEH_MAP24+(uint32_t)(2u*cell);
    const uint16_t raw=Rastan_StageReadWord24Callback(address,(void *)stage);
    const uint16_t row=Rastan_StageReadWord24Callback(address-1u,(void *)stage);
    const unsigned bank=(uint16_t)((uint16_t)(raw<<1)+0x0400u+
        ((raw&0x8000u)!=0u?1u:0u))>>8;
    if(bank<4u)return 0;
    const size_t offset=(size_t)(bank-4u)*65536u+
        (size_t)((row&0x7F00u)>>8)*TILE_BYTES;
    if(offset>setSize || setSize-offset<TILE_BYTES)return 0;
    *out=offset;
    return 1;
}

typedef struct SurveyCheck {
    RastanStageRuntime *stage;
    unsigned reads,writes,failed;
} SurveyCheck;

static uint16_t check_read(uint32_t address,void *user)
{
    SurveyCheck *c=user;
    if(address>=0x040000u && address<0x063000u) {
        unsigned row=c->reads/64u,word=c->reads%64u;
        size_t offset=0u;
        if(row>=TILE_HEIGHT ||
           !tile_offset(c->stage,8u-word/8u,142848u,&offset) ||
           address!=0x040000u+offset+row*TILE_ROW_BYTES+(7u-word%8u)*2u)
            c->failed=1u;
        ++c->reads;
        return 0u;
    }
    return Rastan_StageReadWord24Callback(address,c->stage);
}
static bool check_write(uint16_t address,uint16_t value,void *user)
{
    SurveyCheck *c=user;
    (void)address;(void)value;
    ++c->writes;
    return true;
}

/* Validate all row offsets across the bank boundaries against native
 * UpdateH's actual read sequence, without original game resources. */
static int self_test(void)
{
    const uint16_t words[9]={0u,1u,0x007Fu,0x0080u,0x00FFu,0x0100u,
                            0x0116u,0x8000u,0x807Fu};
    const size_t offsets[9]={0u,512u,65024u,65536u,130560u,131072u,
                             142336u,0u,65024u};
    uint8_t map[22]={9u,0u,1u,0u},flg[22]={9u,0u,1u,0u};
    RastanStageRuntime *stage=calloc(1u,sizeof(*stage));
    if(!stage)return 0;
    for(unsigned i=0u;i<9u;++i) {
        map[4u+2u*i]=(uint8_t)words[i];
        map[5u+2u*i]=(uint8_t)(words[i]>>8);
    }
    int ok=Rastan_StageRuntimeInitDecoded(stage,0u,map,sizeof(map),flg,
        sizeof(flg))==RAST_STAGE_RUNTIME_OK;
    for(unsigned i=0u;i<9u && ok;++i) {
        size_t offset=0u;
        ok=tile_offset(stage,i,142848u,&offset) && offset==offsets[i];
    }
    SurveyCheck check={stage,0u,0u,0u};
    RastanUpdateHRequest request={0};
    RastanUpdateHResult result;
    request.stackAddress=0x4000u;request.worldX=144u;request.worldY=0u;
    request.lineCount=TILE_HEIGHT;request.mapWidthBytes=stage->widthBytes;
    ok=ok && Rastan_UpdateHExecute(&request,check_read,check_write,&check,&result)
        && !check.failed && check.reads==32u*64u && check.writes==32u*65u;
    stage->mapCells[8]=0x0117u;
    size_t offset=0u;
    ok=ok && !tile_offset(stage,8u,142848u,&offset);
    free(stage);
    return ok;
}

/* Generate one offline HTML file from the user's extracted resources.
 * Local report contains original art: never commit or publish it. */
static int write_survey(FILE *f,const CeimGSResources *r)
{
    const RastanStageRuntime *s=&r->stage;
    if(s->phase!=0u && s->phase!=6u && s->phase!=9u)return 0;
    const unsigned level=s->phase/3u+1u;
    const RastanPhaseCheckpointRange range=g_rastanPhaseCheckpointRanges[s->phase];
    const unsigned palette=g_rastanCheckpoints[range.first].palettePtr;
    unsigned invalid=0u;
    if(palette+32u>sizeof(r->resident02))return 0;
    printf("RND%uA checkpoint palettes (survey displays first):",level);
    for(unsigned i=0u;i<range.count;++i)
        printf(" $%04X",(unsigned)g_rastanCheckpoints[range.first+i].palettePtr);
    putchar('\n');
    /* Check the same palette and exact cells consumed by the production
     * pilot. Counts distinguish a missing highlight from a renderer issue. */
    const CeimGSWaterColors colors=CeimGS_WaterColors(r->resident02+palette);
    unsigned selected=0u,counts[16]={0};
    for(size_t cell=0u;cell<s->cellCount;++cell) {
        size_t off=0u;
        if(!CeimGS_WaterCell(s->phase,(unsigned)(cell%s->widthCells),
            (unsigned)(cell/s->widthCells),s->mapCells[cell]))continue;
        if(!tile_offset(s,cell,sizeof(r->stageSet),&off))continue;
        ++selected;
        for(unsigned i=0u;i<TILE_BYTES;++i) {
            const unsigned v=r->stageSet[off+i];
            ++counts[v>>4u];++counts[v&15u];
        }
    }
    printf("Water pilot: %u selected cells; palette pair valid=%u; secondary green valid=%u\n",
        selected,(unsigned)colors.valid,(unsigned)colors.greenValid);
    for(unsigned i=0u;i<16u;++i) {
        const unsigned pos=palette+2u*i;
        const unsigned v=r->resident02[pos]|((unsigned)r->resident02[pos+1u]<<8);
        printf("  index %2u RGB=$%03X pixels=%u%s\n",i,v&0xFFFu,counts[i],
            colors.valid && i==colors.highlight?" WHITE":
            colors.valid && i==colors.dim?" GREEN":
            colors.greenValid && i==colors.greenDim?" SECONDARY DARKER GREEN":"");
    }
    fprintf(f,"<!doctype html><meta charset=utf-8><title>CeimGS - RND%uA waterfall survey</title>\n",level);
    fputs(
          "<style>body{background:#181818;color:#eee;font:15px system-ui;margin:20px}"
          "canvas{image-rendering:pixelated;display:block}#viewport{overflow:auto;max-height:70vh;"
          "border:1px solid #666}button,select{margin:8px}textarea{width:98%;height:130px;"
          "font:14px monospace}#preview{width:96px;height:96px;margin:12px 0}</style>"
          ,f);
    fprintf(f,"<h1>CeimGS - Level %uA waterfall survey</h1>",level);
    fputs("<p>Private local resource view (first checkpoint palette). Select only waterfall cells visible in play; click again to remove."
          " Copy the selected cell report (text only), not this HTML or its artwork."
          " Mixed scenery/water cells require a separate pixel mask.</p>"
          "<label>Zoom <select id=zoom><option value=0.5>0.5x</option>"
          "<option value=1 selected>1x</option><option value=2>2x</option></select></label>"
          "<button id=clear>Clear selection</button><div id=viewport><canvas id=map></canvas></div>"
          "<p id=detail>Click a cell to inspect.</p><canvas id=preview width=32 height=32></canvas>"
          "<textarea id=selection readonly placeholder='Selected cell coordinates and tile IDs'></textarea>"
          "<script>\n",f);
    fprintf(f,"const W=%u,H=%u;\nconst palette=[",(unsigned)s->widthCells,(unsigned)s->heightCells);
    for(unsigned i=0u;i<16u;++i) {
        const unsigned p=palette+i*2u;
        const unsigned v=r->resident02[p]|((unsigned)r->resident02[p+1u]<<8);
        fprintf(f,"%s[%u,%u,%u]",i?",":"",((v>>8)&15u)*17u,
            ((v>>4)&15u)*17u,(v&15u)*17u);
    }
    fputs("];\nconst cells=[\n",f);
    for(size_t i=0u;i<s->cellCount;++i) {
        size_t off=0u;
        int valid=tile_offset(s,i,sizeof(r->stageSet),&off);
        if(!valid)++invalid;
        fprintf(f,"%s[%u,%u,%d]",i?",":"",(unsigned)s->mapCells[i],
            (unsigned)s->flgCells[i],valid?(int)(off/TILE_BYTES):-1);
        if((i&31u)==31u)fputc('\n',f);
    }
    fputs("];\nconst tiles=[\n",f);
    for(size_t i=0u;i<sizeof(r->stageSet)/TILE_BYTES;++i) {
        if(i)fputs(",\n",f);
        fputc('\'',f);
        for(unsigned j=0u;j<TILE_BYTES;++j)
            fprintf(f,"%02x",(unsigned)r->stageSet[i*TILE_BYTES+j]);
        fputc('\'',f);
    }
    fprintf(f,"];\nconst invalid=%u;\n",invalid);
    fputs("const map=document.getElementById('map'),ctx=map.getContext('2d');\n"
          "const preview=document.getElementById('preview').getContext('2d');\n"
          "map.width=W*32;map.height=H*32;ctx.imageSmoothingEnabled=false;\n"
          "const cache=tiles.map(t=>{const img=ctx.createImageData(32,32);"
          "for(let b=0;b<512;b++){const v=parseInt(t.slice(2*b,2*b+2),16);"
          "for(let n=0;n<2;n++){const c=palette[n?v&15:v>>4];"
          "img.data.set([...c,255],(2*b+n)*4);}}return img;});\n"
          "const selected=new Set();const hex=(n,w)=>n.toString(16).toUpperCase().padStart(w,'0');\n"
          "function label(i){const [m,f,t]=cells[i];return 'cell ('+(i%W)+','+Math.floor(i/W)+') MAP=$'"
          "+hex(m,4)+' FLG=$'+hex(f,4)+' SET='+(t<0?'INVALID':'$'+hex(t*512,5));}\n"
          "function paint(i){const x=(i%W)*32,y=Math.floor(i/W)*32,t=cells[i][2];"
          "if(t<0){ctx.fillStyle='#ff00ff';ctx.fillRect(x,y,32,32);}"
          "else ctx.putImageData(cache[t],x,y);"
          "if(selected.has(i)){ctx.strokeStyle='#ffeb00';ctx.lineWidth=2;ctx.strokeRect(x+1,y+1,30,30);}}\n"
          "function update(){document.getElementById('selection').value="
          "Array.from(selected).sort((a,b)=>a-b).map(label).join('\\n');}\n"
          "for(let i=0;i<cells.length;i++)paint(i);\n"
          "map.onclick=e=>{const b=map.getBoundingClientRect();"
          "const x=Math.floor((e.clientX-b.left)*W/b.width),y=Math.floor((e.clientY-b.top)*H/b.height);"
          "if(x<0||x>=W||y<0||y>=H)return;const i=y*W+x,t=cells[i][2];"
          "selected.has(i)?selected.delete(i):selected.add(i);paint(i);update();"
          "document.getElementById('detail').textContent=label(i);"
          "if(t<0){preview.fillStyle='#ff00ff';preview.fillRect(0,0,32,32);}"
          "else preview.putImageData(cache[t],0,0);};\n"
          "document.getElementById('clear').onclick=()=>{const old=Array.from(selected);"
          "selected.clear();old.forEach(paint);update();};\n"
          "document.getElementById('zoom').onchange=e=>{const z=Number(e.target.value);"
          "map.style.width=map.width*z+'px';map.style.height=map.height*z+'px';};\n"
          "if(invalid)document.getElementById('detail').textContent="
          "invalid+' cells have invalid SET addresses (magenta); inspect before using them.';\n"
          "</script>\n",f);
    printf("RND%uA: %u x %u cells, %u invalid SET references\n",
        level,(unsigned)s->widthCells,(unsigned)s->heightCells,invalid);
    return !ferror(f);
}

int main(int argc,char **argv)
{
    if(argc==2 && strcmp(argv[1],"--self-test")==0) {
        if(!self_test()) { fputs("FAIL tile decoder/native renderer cross-check\n",stderr);return 1; }
        puts("PASS tile decoder/native renderer cross-check (2048 native SET reads)");
        return 0;
    }
    unsigned phase=0u;
    if(argc==4) {
        if(strcmp(argv[3],"1A")==0)phase=0u;
        else if(strcmp(argv[3],"3A")==0)phase=6u;
        else if(strcmp(argv[3],"4A")==0)phase=9u;
        else {
            fputs("Supported waterfall surveys: 1A, 3A, 4A.\n",stderr);
            return 1;
        }
    } else if(argc!=3) {
        fputs("Usage: ceimgs_stage_tile_inspect <resource root> <private output.html> [1A|3A|4A]\n"
              "       ceimgs_stage_tile_inspect --self-test\n",stderr);
        return 1;
    }
    CeimGSResourceError error={0};
    CeimGSResources *r=CeimGS_LoadResources(read_resource,argv[1],&error);
    if(!r) {
        fprintf(stderr,"Resource load failed: %s (status %u, owner %u)\n",
            error.path?error.path:"unknown",(unsigned)error.status,error.ownerStatus);
        return 1;
    }
    if(phase!=0u && !CeimGS_LoadPhase(r,(uint8_t)phase)) {
        fprintf(stderr,"Could not load original RND%uA resources.\n",phase/3u+1u);
        CeimGS_FreeResources(r);
        return 1;
    }
    FILE *f=fopen(argv[2],"wx");
    int ok=0;
    if(f) {
        ok=write_survey(f,r);
        if(fclose(f)!=0)ok=0;
        if(!ok)remove(argv[2]);
    }
    CeimGS_FreeResources(r);
    if(!ok)fputs("Survey failed: output must be a new writable local file.\n",stderr);
    else printf("Private scenery survey: %s\n",argv[2]);
    return ok?0:1;
}
