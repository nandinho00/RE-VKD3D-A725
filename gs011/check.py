"""Run in the patched upstream tree after building build-64. Host-only checks."""
from pathlib import Path
import subprocess, tempfile, re
def read(p): return Path(p).read_text()
def extract(s, a, b):
    start = s.index(a)
    return s[start:s.index(b, start)]
header = read("include/vkd3d_shader.h")
db = next(Path("build-64/libs/vkd3d").rglob("vkd3d_proton_app_workarounds.h")).read_text()
tag = re.search(r'VKD3D_STRING_COMPARE_EXACT, "re9.exe", &quirks_(\w+)', db)[1]
table = extract(db, 'static const struct vkd3d_shader_quirk_hash hashes_'+tag, 'static const struct vkd3d_shader_quirk_info quirks_'+tag)
table += next(l for l in db.splitlines() if "quirks_"+tag+" =" in l)
assert len(table.splitlines()) == 5
work = read('libs/vkd3d/device_workarounds.c')
sel = read('libs/vkd3d-shader/vkd3d_shader_main.c')
converter = read('libs/vkd3d-shader/dxil.c')
src = r"""
#include <stdbool.h>
#include <stdint.h>
#include <assert.h>
#include <string.h>
#include <stdio.h>
#include "dxil_spirv_c.h"
#define ARRAY_SIZE(x) (sizeof(x)/sizeof(*(x)))
#define ERR(...) printf(__VA_ARGS__)
#define WARN(...) printf(__VA_ARGS__)
#define VKD3D_STRING_COMPARE_EXACT 1
typedef uint64_t vkd3d_shader_hash_t, vkd3d_shader_quirks_t;
"""
src += '\n'.join(l for l in header.splitlines() if l.startswith('#define VKD3D_SHADER_QUIRK_'))+'\n'
src += read("include/private/vkd3d_gs01.h")
src += extract(header, "struct vkd3d_shader_quirk_hash\n", "    vkd3d_shader_quirks_t global_quirks;")+"    vkd3d_shader_quirks_t global_quirks;\n};\n"
src += table+'\n#define PROFILE quirks_'+tag+'\n'
src += """
struct meta {int mode; const char *name; const struct vkd3d_shader_quirk_info *info;};
struct vkd3d_shader_quirk_info vkd3d_shader_quirk_info_template;
#include <stdlib.h>
bool vkd3d_get_env_var(const char *key, char *v, size_t n){
    const char *p=getenv(key);
    if(!p || !*p || strlen(p)>=n) return false;
    strcpy(v,p);
    return true;
}
""" + extract(work,'bool vkd3d_gs01_re9;', 'static vkd3d_shader_quirks_t gs011_select_profile') + extract(work,'static vkd3d_shader_quirks_t gs011_select_profile', '\n}') + """
}
""" + extract(read("include/private/hashmap.h"), "static inline uint64_t hash_fnv1_init()", "#endif") + """
uint64_t cache_key(void){
    uint64_t key=hash_fnv1_init();
""" + extract(read("libs/vkd3d/device.c"), 'key = hash_fnv1_iterate_string(key, "RE9-GS01.1-v1");', '        if (gs01_first') + """
    return key;
}
void check_cache(char *path){
    struct {char read_path[512];} local={"vkd3d-proton"}, *cache=&local;
    #define vkd3d_strlcat(d,n,s) strcat(d,s)
""" + extract(read('libs/vkd3d/cache.c'),'    if (vkd3d_gs01_re9)', '\n#ifdef _WIN32') + """
    strcpy(path,cache->read_path);
}
void select_app(const struct meta *meta) {
""" + extract(work, '            vkd3d_shader_quirk_info_template = *meta->info;', '            INFO("Detected game') + """
}
struct vkd3d_shader_compile_arguments { const struct vkd3d_shader_quirk_info *quirks; };
uint64_t select_shader(const struct vkd3d_shader_compile_arguments *compile_args, uint64_t shader_hash, const char *entry){
    uint64_t quirks = 0;
    unsigned i;
""" + extract(sel, '    if (compile_args && compile_args->quirks)', '\n}') + """
}
struct vkd3d_shader_interface_info {unsigned flags;};
static unsigned flags;
dxil_spv_result dxil_spv_converter_add_option(dxil_spv_converter c,const dxil_spv_option_base *o){
    if(o->type == DXIL_SPV_OPTION_DESCRIPTOR_HEAP_ROBUSTNESS) flags |= 4;
    else if(o->type == DXIL_SPV_OPTION_SHADER_QUIRK){
        switch(((const dxil_spv_option_shader_quirk*)o)->quirk){
        case DXIL_SPV_SHADER_QUIRK_CLAMP_WAVE_SIZE_TO_THREAD_GROUP_32: flags |= 1; break;
        case DXIL_SPV_SHADER_QUIRK_NON_SEMANTIC_SIGNAL_CONCURRENT_WORKGROUP: flags |= 2; break;
        default: assert(0);
        }
    } else assert(0);
    return DXIL_SPV_SUCCESS;
}
""" + next(l for l in header.splitlines() if 'VKD3D_SHADER_INTERFACE_RAW_VA_ALIAS_DESCRIPTOR_BUFFER ' in l and '=' in l).strip().replace('=', '').replace(',', '').join(['#define ', '\n'])
src += extract(converter,'static const struct vkd3d_quirk_to_dxil_mapping','static bool vkd3d_dxil_converter_can_use_soft_float_fp16_conv')
src += """
int main(void){
    struct meta m = {1,"PRAGMATA.exe",&PROFILE};
    struct vkd3d_shader_compile_arguments args = {&vkd3d_shader_quirk_info_template};
    select_app(&m);
    assert(!vkd3d_gs01_re9 && select_shader(&args,1,"Other")==0);
    m.name="re9.exe";
    const char *keys[]={"VKD3D_RE9_GS01_ROBUSTNESS","VKD3D_RE9_GS01_WAVE_CLAMP","VKD3D_RE9_GS01_FAIR_SCHEDULING"};
    const char *names[]={"PersistentClusterCulling","PersistentShadowClusterCulling","Other",NULL};
    uint64_t hashes[8];
    char paths[8][512];
    for(int i=0;i<3;i++) unsetenv(keys[i]);
    select_app(&m);
    assert(!args.quirks->global_quirks);
    setenv(keys[0],"11",1);
    select_app(&m);
    assert(!args.quirks->global_quirks);
    for(unsigned int k=0;k<8;k++){
        char mode[4]={0};
        for(int i=0;i<3;i++){
            mode[i]=(k & (4>>i))?'1':'0';
            setenv(keys[i],mode[i]=='1'?"1":"0",1);
        }
        select_app(&m);
        assert(vkd3d_gs01_re9 && args.quirks->num_entry_points==2 && !args.quirks->default_quirks);
        uint64_t exp=(k&4?0x10000ull:0)|(k&2?0x400000000ull:0)|(k&1?0x800000000ull:0);
        assert(!strcmp(vkd3d_gs011_mode,mode) && args.quirks->global_quirks==exp);
        hashes[k]=cache_key();
        check_cache(paths[k]);
        assert(strstr(paths[k],mode));
        for(unsigned prev=0;prev<k;prev++) assert(hashes[prev]!=hashes[k] && strcmp(paths[prev],paths[k]));
        for(int i=0;i<4;i++){
            uint64_t mask=select_shader(&args,1,names[i]);
            assert(mask==(exp|(i<2?0xc00000000ull:0)));
            for(int j=0;j<2;j++){
                struct vkd3d_shader_interface_info it={j?VKD3D_SHADER_INTERFACE_RAW_VA_ALIAS_DESCRIPTOR_BUFFER:0};
                flags=0;
                assert(vkd3d_dxil_converter_set_quirks(NULL,&it,mask));
                assert(flags==((mask>>34)&3u)+(j && (k&4)?4u:0u));
            }
        }
    }
    unsigned seen=0;
    assert(gs01_first(&seen) && !gs01_first(&seen));
    puts("PASS: 8 modes, 8 cache suffixes and keys, 64 converter cases, missing/invalid controls, other app, limiter");
}
"""
with tempfile.TemporaryDirectory() as t:
    subprocess.run(['cc','-std=gnu11','-Isubprojects/dxil-spirv','-x','c','-','-o',t+'/check'],input=src,text=True,check=True)
    subprocess.run([t+'/check'],check=True)
