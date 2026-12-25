/*
    Project: LegacyStrike
    Author: D4NTE
    Repository: github.com/D4NTE98/LegacyStrike.git
    License: GNU General Public License v3.0

    Class/File: Renderer.cpp
    Module: client / src / rendering

    Dependencies:
    - OpenGL
    - GLFW
    - GLM
    - Dear ImGui
    - LegacyStrike Engine
    - C++20

    Used assets:
    - User-supplied original Counter-Strike compatible models, maps, textures and sounds may be used for testing and compatibility.
    - Rights to third-party game assets remain with their respective owners.
*/

#include "Renderer.hpp"

#include <GLFW/glfw3.h>
#include <algorithm>
#include <map>
#include <cstddef>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <sstream>
#include <iostream>
#include <functional>
#include <vector>
#include <glm/geometric.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

namespace LegacyStrike {
namespace {

#pragma pack(push, 1)
struct BmpFileHeader {
    std::uint16_t type;
    std::uint32_t size;
    std::uint16_t reserved1;
    std::uint16_t reserved2;
    std::uint32_t pixelOffset;
};
struct BmpInfoHeader {
    std::uint32_t size;
    std::int32_t width;
    std::int32_t height;
    std::uint16_t planes;
    std::uint16_t bitsPerPixel;
    std::uint32_t compression;
    std::uint32_t imageSize;
    std::int32_t xPpm;
    std::int32_t yPpm;
    std::uint32_t colorsUsed;
    std::uint32_t colorsImportant;
};
#pragma pack(pop)

std::string loadShaderSource(const char* name, const char* fallback) {
    std::ifstream input(assetPath(std::string("shaders/") + name));
    if (!input) return fallback;
    std::ostringstream stream;
    stream << input.rdbuf();
    const auto source = stream.str();
    return source.empty() ? std::string(fallback) : source;
}

bool hdrActive = false;

class WorldLighting {
public:
    using Create = GLuint (APIENTRY*)(GLenum);
    using Source = void (APIENTRY*)(GLuint, GLsizei, const char* const*, const GLint*);
    using Action = void (APIENTRY*)(GLuint);
    using Status = void (APIENTRY*)(GLuint, GLenum, GLint*);
    using Program = GLuint (APIENTRY*)();
    using Attach = void (APIENTRY*)(GLuint, GLuint);
    Action use = nullptr, destroy = nullptr;
    GLuint program = 0, white = 0;
    bool attempted = false;

    template<class T> static T proc(const char* name) {
        return reinterpret_cast<T>(glfwGetProcAddress(name));
    }

    void init() {
        if (attempted) return;
        attempted = true;
        auto create = proc<Create>("glCreateShader");
        auto source = proc<Source>("glShaderSource");
        auto compile = proc<Action>("glCompileShader");
        auto status = proc<Status>("glGetShaderiv");
        auto deleteShader = proc<Action>("glDeleteShader");
        auto createProgram = proc<Program>("glCreateProgram");
        auto attach = proc<Attach>("glAttachShader");
        auto link = proc<Action>("glLinkProgram");
        auto programStatus = proc<Status>("glGetProgramiv");
        use = proc<Action>("glUseProgram");
        destroy = proc<Action>("glDeleteProgram");
        if (!create || !source || !compile || !status || !deleteShader || !createProgram ||
            !attach || !link || !programStatus || !use || !destroy) return;
        const std::string vsSource = loadShaderSource("world.vert", R"GLSL(#version 120
varying vec3 position;
varying vec3 normal;
varying vec3 sun;
varying vec3 worldPosition;
void main() {
    worldPosition = gl_Vertex.xyz;
    position = (gl_ModelViewMatrix * gl_Vertex).xyz;
    normal = gl_NormalMatrix * gl_Normal;
    sun = mat3(gl_ModelViewMatrix) * normalize(vec3(-0.42,0.64,-0.58));
    gl_TexCoord[0] = gl_MultiTexCoord0;
    gl_FrontColor = gl_Color;
    gl_BackColor = gl_Color;
    gl_Position = ftransform();
}
)GLSL");
        const char* vs = vsSource.c_str();
        const std::string fsSource = loadShaderSource("world.frag", R"GLSL(#version 120
uniform sampler2D albedo;
uniform int hdr;
uniform int flashlightEnabled;
uniform int shadowsEnabled;
uniform sampler2D shadow0;
uniform sampler2D shadow1;
uniform sampler2D shadow2;
uniform mat4 light0;
uniform mat4 light1;
uniform mat4 light2;
uniform float shadowTexel;
varying vec3 worldPosition;
varying vec3 position;
varying vec3 normal;
varying vec3 sun;
float pcf(sampler2D tex, mat4 matrix, float bias) {
    vec4 clip=matrix*vec4(worldPosition,1.0);
    vec3 p=clip.xyz/clip.w*0.5+0.5;
    if(p.x<0.002||p.x>0.998||p.y<0.002||p.y>0.998||p.z<0.0||p.z>1.0) return 1.0;
    float sum=0.0;
    for(int x=-2;x<=2;++x) for(int y=-2;y<=2;++y)
        sum+=p.z-bias<=texture2D(tex,p.xy+vec2(float(x),float(y))*shadowTexel).r?1.0:0.0;
    return sum/25.0;
}
void main() {
    vec3 base = pow(max(texture2D(albedo, gl_TexCoord[0].xy).rgb * gl_Color.rgb, vec3(0.0)), vec3(2.2));
    vec3 N = normalize(normal);
    vec2 uv=gl_TexCoord[0].xy;
    float h=dot(texture2D(albedo,uv).rgb,vec3(0.299,0.587,0.114));
    vec3 dpdx=dFdx(position), dpdy=dFdy(position);
    vec3 gradient=(cross(dpdy,N)*dFdx(h)+cross(N,dpdx)*dFdy(h));
    float determinant=dot(dpdx,cross(dpdy,N));
    if(abs(determinant)>0.000001) N=normalize(N-gradient/determinant*0.003);
    vec3 L = normalize(sun);
    vec3 V = normalize(-position);
    vec3 H = (L+V) / max(length(L+V), 0.0001);
    float nl = max(dot(N,L),0.0);
    float nv = max(dot(N,V),0.001);
    float nh = max(dot(N,H),0.0);
    float vh = max(dot(V,H),0.0);
    float rough = 0.88;
    float a2 = pow(rough,4.0);
    float d = a2 / (3.14159 * pow(nh*nh*(a2-1.0)+1.0,2.0));
    float k = pow(rough+1.0,2.0)/8.0;
    float g = nv/(nv*(1.0-k)+k) * nl/(nl*(1.0-k)+k);
    vec3 f = vec3(0.04)+vec3(0.96)*pow(1.0-vh,5.0);
    vec3 spec = d*g*f/max(4.0*nv*nl,0.001);
    float visibility=1.0;
    if(shadowsEnabled!=0){
        float dist=length(position);
        float bias=max(0.00035,0.0015*(1.0-nl));
        if(dist<18.0) visibility=mix(pcf(shadow0,light0,bias),pcf(shadow1,light1,bias),smoothstep(14.0,18.0,dist));
        else if(dist<48.0) visibility=mix(pcf(shadow1,light1,bias),pcf(shadow2,light2,bias),smoothstep(40.0,48.0,dist));
        else if(dist<110.0) visibility=mix(pcf(shadow2,light2,bias),1.0,smoothstep(95.0,110.0,dist));
    }
    vec3 color = base * vec3(0.43,0.47,0.53)
        + ((1.0-f)*base/3.14159+spec)*vec3(3.0,2.78,2.45)*nl*mix(0.10,1.0,visibility)*smoothstep(0.12,0.72,max(gl_Color.r,max(gl_Color.g,gl_Color.b)));
    if (flashlightEnabled != 0) {
        float distanceToLight = length(position);
        vec3 toLight = -position / max(distanceToLight, 0.001);
        float cone = smoothstep(0.84, 0.97, toLight.z);
        float falloff = 1.0 / (1.0 + 0.035 * distanceToLight * distanceToLight);
        vec3 flashlightAlbedo = pow(max(texture2D(albedo, uv).rgb, vec3(0.0)), vec3(2.2));
        float incidence = abs(dot(normalize(normal), toLight));
        color += flashlightAlbedo * vec3(4.0, 3.9, 3.6) * cone * falloff * (0.12 + 0.88 * incidence);
    }
    if (hdr != 0) { gl_FragColor = vec4(color,1.0); return; }
    color = clamp((color*(2.51*color+0.03))/(color*(2.43*color+0.59)+0.14),0.0,1.0);
    gl_FragColor = vec4(pow(color,vec3(1.0/2.2)),1.0);
}
)GLSL");
        const char* fs = fsSource.c_str();
        GLuint shaders[2] = {create(0x8B31), create(0x8B30)};
        const char* sources[2] = {vs, fs};
        bool valid = true;
        for (int i=0;i<2;++i) {
            source(shaders[i],1,&sources[i],nullptr);
            compile(shaders[i]);
            GLint ok=0;
            status(shaders[i],0x8B81,&ok);
            if (!ok) {
                using Log = void (APIENTRY*)(GLuint, GLsizei, GLsizei*, char*);
                auto log = proc<Log>("glGetShaderInfoLog");
                char message[4096]{};
                if (log) log(shaders[i], sizeof(message), nullptr, message);
                std::cerr << "[renderer] World shader: " << message << '\n';
            }
            valid = valid && ok;
        }
        if (valid) {
            program=createProgram();
            attach(program,shaders[0]); attach(program,shaders[1]);
            link(program);
            GLint ok=0;
            programStatus(program,0x8B82,&ok);
            if (!ok) { destroy(program); program=0; }
        }
        for (auto shader : shaders) deleteShader(shader);
        if (!program) return;
        const unsigned char pixel[4]={255,255,255,255};
        glGenTextures(1,&white);
        glBindTexture(GL_TEXTURE_2D,white);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,1,1,0,GL_RGBA,GL_UNSIGNED_BYTE,pixel);
        glBindTexture(GL_TEXTURE_2D,0);
    }

    void shutdown() {
        if (program && destroy) destroy(program);
        if (white) glDeleteTextures(1,&white);
        program=white=0;
        attempted=false;
    }
};

WorldLighting worldLighting;

struct HdrTarget {
    using Generate = void (APIENTRY*)(GLsizei, GLuint*);
    using Bind = void (APIENTRY*)(GLenum, GLuint);
    using Delete = void (APIENTRY*)(GLsizei, const GLuint*);
    using Attach = void (APIENTRY*)(GLenum, GLenum, GLenum, GLuint, GLint);
    using Check = GLenum (APIENTRY*)(GLenum);
    GLuint fbo=0, color=0, depth=0, program=0;
    int width=0, height=0;
    Bind bind=nullptr;
    Delete release=nullptr;
    WorldLighting::Action use=nullptr, destroy=nullptr;

    void clear() {
        if (fbo && release) release(1,&fbo);
        if (color) glDeleteTextures(1,&color);
        if (depth) glDeleteTextures(1,&depth);
        fbo=color=depth=0;
        width=height=0;
    }

    bool initProgram() {
        if (program) return true;
        auto create=WorldLighting::proc<WorldLighting::Create>("glCreateShader");
        auto source=WorldLighting::proc<WorldLighting::Source>("glShaderSource");
        auto compile=WorldLighting::proc<WorldLighting::Action>("glCompileShader");
        auto status=WorldLighting::proc<WorldLighting::Status>("glGetShaderiv");
        auto del=WorldLighting::proc<WorldLighting::Action>("glDeleteShader");
        auto make=WorldLighting::proc<WorldLighting::Program>("glCreateProgram");
        auto attach=WorldLighting::proc<WorldLighting::Attach>("glAttachShader");
        auto link=WorldLighting::proc<WorldLighting::Action>("glLinkProgram");
        auto check=WorldLighting::proc<WorldLighting::Status>("glGetProgramiv");
        use=WorldLighting::proc<WorldLighting::Action>("glUseProgram");
        destroy=WorldLighting::proc<WorldLighting::Action>("glDeleteProgram");
        if (!create||!source||!compile||!status||!del||!make||!attach||!link||!check||!use||!destroy) return false;
        const std::string vsSource = loadShaderSource("resolve.vert", R"GLSL(#version 120
void main(){ gl_Position=gl_Vertex; gl_TexCoord[0]=gl_MultiTexCoord0; }
)GLSL");
        const char* vs = vsSource.c_str();
        const std::string fsSource = loadShaderSource("resolve.frag", R"GLSL(#version 120
uniform sampler2D scene;
uniform sampler2D sceneDepth;
uniform vec2 pixel;
uniform int enableSSAO;
uniform int enableBloom;
uniform int enableFXAA;
float linearDepth(vec2 uv) {
    float z=texture2D(sceneDepth,uv).r*2.0-1.0;
    return (2.0*0.05*320.0)/(320.0+0.05-z*(320.0-0.05));
}
vec3 bright(vec2 uv) {
    vec3 c=max(texture2D(scene,uv).rgb,vec3(0.0));
    float l=max(max(c.r,c.g),c.b);
    return c*max(l-0.85,0.0)/max(l,0.001);
}
void main(){
    vec2 uv=gl_TexCoord[0].xy;
    vec3 c=max(texture2D(scene,uv).rgb,vec3(0.0));
    vec3 n=texture2D(scene,uv+vec2(0.0,pixel.y)).rgb;
    vec3 e=texture2D(scene,uv+vec2(pixel.x,0.0)).rgb;
    vec3 w=texture2D(scene,uv-vec2(pixel.x,0.0)).rgb;
    vec3 south=texture2D(scene,uv-vec2(0.0,pixel.y)).rgb;
    vec3 weights=vec3(0.2126,0.7152,0.0722);
    float horizontal=abs(dot(e-w,weights));
    float vertical=abs(dot(n-south,weights));
    float contrast=max(horizontal,vertical);
    float edge=smoothstep(0.08,0.35,contrast)*0.35;
    if(enableFXAA!=0) {
        float nw=dot(texture2D(scene,uv-pixel).rgb,weights);
        float ne=dot(texture2D(scene,uv+vec2(pixel.x,-pixel.y)).rgb,weights);
        float sw=dot(texture2D(scene,uv+vec2(-pixel.x,pixel.y)).rgb,weights);
        float se=dot(texture2D(scene,uv+pixel).rgb,weights);
        vec2 dir=vec2(-((nw+ne)-(sw+se)),(nw+sw)-(ne+se));
        float reduce=max((nw+ne+sw+se)*0.03125,0.0078125);
        dir=clamp(dir/(min(abs(dir.x),abs(dir.y))+reduce),-8.0,8.0)*pixel;
        vec3 a=0.5*(texture2D(scene,uv+dir*(-0.166667)).rgb+texture2D(scene,uv+dir*0.166667).rgb);
        vec3 b=a*0.5+0.25*(texture2D(scene,uv-dir*0.5).rgb+texture2D(scene,uv+dir*0.5).rgb);
        float lo=min(dot(c,weights),min(min(nw,ne),min(sw,se)));
        float hi=max(dot(c,weights),max(max(nw,ne),max(sw,se)));
        float lb=dot(b,weights);
        if(hi-lo>max(0.0312,hi*0.125)) c=(lb<lo||lb>hi)?a:b;
    }
    float d=linearDepth(uv);
    float occlusion=0.0;
    float samples=0.0;
    vec3 bloom=bright(uv)*0.20;
    for(int i=0;i<8;++i){
        float angle=float(i)*0.78539816;
        vec2 dir=vec2(cos(angle),sin(angle));
        if(enableSSAO!=0) for(int ring=1;ring<=3;++ring) {
            float radius=clamp(0.20/(max(d,0.2)*pixel.y),2.0,32.0)*float(ring)/3.0;
            vec2 offset=dir*pixel*radius;
            float neighbor=linearDepth(clamp(uv+offset,pixel,1.0-pixel));
            float delta=d-neighbor;
            float weight=1.0/(1.0+float(ring)*0.35);
            occlusion+=smoothstep(0.035,0.16,delta)*(1.0-smoothstep(0.25,0.85,delta))*weight;
            samples+=weight;
        }
        if(enableBloom!=0) bloom+=bright(clamp(uv+dir*pixel*5.0,pixel,1.0-pixel))*0.065;
        if(enableBloom!=0) bloom+=bright(clamp(uv+dir*pixel*11.0,pixel,1.0-pixel))*0.035;
    }
    if(d<319.0) c*=1.0-0.48*clamp(occlusion/max(samples,0.001),0.0,1.0);
    if(enableBloom!=0) c+=bloom*0.22;
    c*=1.06;
    c=clamp((c*(2.51*c+0.03))/(c*(2.43*c+0.59)+0.14),0.0,1.0);
    c=pow(c,vec3(1.0/2.2));
    float luminance=dot(c,weights);
    c=mix(vec3(luminance),c,1.06);
    vec2 centered=uv*2.0-1.0;
    c*=1.0-0.10*smoothstep(0.45,1.7,dot(centered,centered));
    gl_FragColor=vec4(clamp(c,0.0,1.0),1.0);
}
)GLSL");
        const char* fs = fsSource.c_str();
        GLuint shaders[]={create(0x8B31),create(0x8B30)};
        const char* sources[]={vs,fs};
        bool valid=true;
        for(int i=0;i<2;++i){
            source(shaders[i],1,&sources[i],nullptr); compile(shaders[i]);
            GLint ok=0; status(shaders[i],0x8B81,&ok); valid=valid&&ok;
        }
        if(valid){
            program=make(); attach(program,shaders[0]); attach(program,shaders[1]); link(program);
            GLint ok=0; check(program,0x8B82,&ok);
            if(!ok){destroy(program);program=0;}
        }
        for(auto shader:shaders) del(shader);
        return program!=0;
    }

    bool begin(int w,int h) {
        if(w<=0||h<=0||!initProgram()) return false;
        if(!fbo||width!=w||height!=h){
            clear();
            auto gen=WorldLighting::proc<Generate>("glGenFramebuffers");
            bind=WorldLighting::proc<Bind>("glBindFramebuffer");
            release=WorldLighting::proc<Delete>("glDeleteFramebuffers");
            auto attach=WorldLighting::proc<Attach>("glFramebufferTexture2D");
            auto check=WorldLighting::proc<Check>("glCheckFramebufferStatus");
            if(!gen||!bind||!release||!attach||!check) return false;
            gen(1,&fbo); bind(0x8D40,fbo);
            glGenTextures(1,&color); glBindTexture(GL_TEXTURE_2D,color);
            glTexImage2D(GL_TEXTURE_2D,0,0x881A,w,h,0,GL_RGBA,GL_FLOAT,nullptr);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,0x812F);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,0x812F);
            attach(0x8D40,0x8CE0,GL_TEXTURE_2D,color,0);
            glGenTextures(1,&depth); glBindTexture(GL_TEXTURE_2D,depth);
            glTexImage2D(GL_TEXTURE_2D,0,0x81A6,w,h,0,GL_DEPTH_COMPONENT,GL_UNSIGNED_INT,nullptr);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,0x812F);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,0x812F);
            attach(0x8D40,0x8D00,GL_TEXTURE_2D,depth,0);
            glBindTexture(GL_TEXTURE_2D,0);
            if(check(0x8D40)!=0x8CD5){bind(0x8D40,0);clear();return false;}
            width=w;height=h;
        }
        bind(0x8D40,fbo);
        return true;
    }

    bool ssao=true, bloom=true, fxaa=true;
    void finish(){
        if(!hdrActive) return;
        hdrActive=false;
        bind(0x8D40,0);
        glViewport(0,0,width,height);
        glPushAttrib(GL_ENABLE_BIT|GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT|GL_TEXTURE_BIT);
        glDisable(GL_DEPTH_TEST); glDisable(GL_BLEND); glDisable(GL_CULL_FACE);
        glDepthMask(GL_FALSE);
        glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D,color);
        use(program);
        using Active = void (APIENTRY*)(GLenum);
        using Location = GLint (APIENTRY*)(GLuint,const char*);
        using Uniform = void (APIENTRY*)(GLint,GLint);
        using Uniform2 = void (APIENTRY*)(GLint,GLfloat,GLfloat);
        auto active=WorldLighting::proc<Active>("glActiveTexture");
        auto location=WorldLighting::proc<Location>("glGetUniformLocation");
        auto uniform=WorldLighting::proc<Uniform>("glUniform1i");
        auto uniform2=WorldLighting::proc<Uniform2>("glUniform2f");
        if(active&&location&&uniform&&uniform2){
            active(0x84C1); glBindTexture(GL_TEXTURE_2D,depth);
            active(0x84C0); glBindTexture(GL_TEXTURE_2D,color);
            uniform(location(program,"scene"),0);
            uniform(location(program,"sceneDepth"),1);
            uniform(location(program,"enableSSAO"),ssao?1:0);
            uniform(location(program,"enableBloom"),bloom?1:0);
            uniform(location(program,"enableFXAA"),fxaa?1:0);
            uniform2(location(program,"pixel"),1.0f/width,1.0f/height);
        }
        glBegin(GL_QUADS);
        glTexCoord2f(0,0);glVertex2f(-1,-1);
        glTexCoord2f(1,0);glVertex2f(1,-1);
        glTexCoord2f(1,1);glVertex2f(1,1);
        glTexCoord2f(0,1);glVertex2f(-1,1);
        glEnd();
        use(0);
        if(active){active(0x84C1);glBindTexture(GL_TEXTURE_2D,0);active(0x84C0);}
        glPopAttrib();
    }

    void shutdown(){clear();if(program&&destroy)destroy(program);program=0;hdrActive=false;}
};

HdrTarget hdrTarget;

struct WorldVertex {
    GLfloat position[3], normal[3], uv[2], color[4];
};

struct WorldGeometry {
    struct Batch { GLuint texture; GLint first; GLsizei count; };
    using Generate = void (APIENTRY*)(GLsizei, GLuint*);
    using Bind = void (APIENTRY*)(GLenum, GLuint);
    using Upload = void (APIENTRY*)(GLenum, std::ptrdiff_t, const void*, GLenum);
    using Delete = void (APIENTRY*)(GLsizei, const GLuint*);
    GLuint buffer = 0;
    Bind bind = nullptr;
    Delete release = nullptr;
    std::vector<Batch> batches;

    bool upload(const std::map<GLuint, std::vector<WorldVertex>>& groups) {
        auto generate = WorldLighting::proc<Generate>("glGenBuffers");
        bind = WorldLighting::proc<Bind>("glBindBuffer");
        auto data = WorldLighting::proc<Upload>("glBufferData");
        release = WorldLighting::proc<Delete>("glDeleteBuffers");
        if (!generate || !bind || !data || !release) return false;
        std::vector<WorldVertex> vertices;
        for (const auto& [texture, group] : groups) {
            batches.push_back({texture, static_cast<GLint>(vertices.size()), static_cast<GLsizei>(group.size())});
            vertices.insert(vertices.end(), group.begin(), group.end());
        }
        if (vertices.empty()) return false;
        generate(1, &buffer);
        if (!buffer) { batches.clear(); return false; }
        bind(0x8892, buffer);
        data(0x8892, static_cast<std::ptrdiff_t>(vertices.size()*sizeof(WorldVertex)), vertices.data(), 0x88E4);
        bind(0x8892, 0);
        return true;
    }

    void draw() const {
        bind(0x8892, buffer);
        glEnableClientState(GL_VERTEX_ARRAY);
        glEnableClientState(GL_NORMAL_ARRAY);
        glEnableClientState(GL_TEXTURE_COORD_ARRAY);
        glEnableClientState(GL_COLOR_ARRAY);
        glVertexPointer(3, GL_FLOAT, sizeof(WorldVertex), reinterpret_cast<const void*>(offsetof(WorldVertex, position)));
        glNormalPointer(GL_FLOAT, sizeof(WorldVertex), reinterpret_cast<const void*>(offsetof(WorldVertex, normal)));
        glTexCoordPointer(2, GL_FLOAT, sizeof(WorldVertex), reinterpret_cast<const void*>(offsetof(WorldVertex, uv)));
        glColorPointer(4, GL_FLOAT, sizeof(WorldVertex), reinterpret_cast<const void*>(offsetof(WorldVertex, color)));
        for (const auto& batch : batches) {
            if (batch.texture) glEnable(GL_TEXTURE_2D); else glDisable(GL_TEXTURE_2D);
            glBindTexture(GL_TEXTURE_2D, batch.texture ? batch.texture : worldLighting.white);
            glDrawArrays(GL_TRIANGLES, batch.first, batch.count);
        }
        glDisableClientState(GL_COLOR_ARRAY);
        glDisableClientState(GL_TEXTURE_COORD_ARRAY);
        glDisableClientState(GL_NORMAL_ARRAY);
        glDisableClientState(GL_VERTEX_ARRAY);
        bind(0x8892, 0);
    }

    void clear() {
        if (buffer && release) release(1, &buffer);
        buffer = 0;
        batches.clear();
    }
};

WorldGeometry worldGeometry;

struct CascadedShadows {
    static constexpr int resolution=3072;
    GLuint fbo=0, textures[3]{};
    glm::mat4 matrices[3]{};
    HdrTarget::Bind bind=nullptr;
    HdrTarget::Delete release=nullptr;
    bool ready=false, attempted=false;

    bool init(){
        if(attempted) return ready;
        attempted=true;
        auto gen=WorldLighting::proc<HdrTarget::Generate>("glGenFramebuffers");
        bind=WorldLighting::proc<HdrTarget::Bind>("glBindFramebuffer");
        release=WorldLighting::proc<HdrTarget::Delete>("glDeleteFramebuffers");
        auto attach=WorldLighting::proc<HdrTarget::Attach>("glFramebufferTexture2D");
        auto check=WorldLighting::proc<HdrTarget::Check>("glCheckFramebufferStatus");
        if(!gen||!bind||!release||!attach||!check) return false;
        gen(1,&fbo); if(!fbo)return false;
        glGenTextures(3,textures);
        bind(0x8D40,fbo);
        glDrawBuffer(GL_NONE);glReadBuffer(GL_NONE);
        ready=true;
        for(auto tex:textures){
            glBindTexture(GL_TEXTURE_2D,tex);
            glTexImage2D(GL_TEXTURE_2D,0,0x81A6,resolution,resolution,0,GL_DEPTH_COMPONENT,GL_UNSIGNED_INT,nullptr);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,0x812F);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,0x812F);
            attach(0x8D40,0x8D00,GL_TEXTURE_2D,tex,0);
            ready=ready&&check(0x8D40)==0x8CD5;
        }
        bind(0x8D40,hdrActive?hdrTarget.fbo:0);
        glBindTexture(GL_TEXTURE_2D,0);
        return ready;
    }

    bool render(const glm::vec3& camera, GLuint list){
        if(!init())return false;
        auto attach=WorldLighting::proc<HdrTarget::Attach>("glFramebufferTexture2D");
        glPushAttrib(GL_VIEWPORT_BIT|GL_ENABLE_BIT|GL_DEPTH_BUFFER_BIT|GL_COLOR_BUFFER_BIT|GL_POLYGON_BIT|GL_TEXTURE_BIT);
        bind(0x8D40,fbo);
        glViewport(0,0,resolution,resolution);
        glEnable(GL_DEPTH_TEST);glDepthMask(GL_TRUE);glDepthFunc(GL_LEQUAL);
        glDisable(GL_BLEND);glDisable(GL_CULL_FACE);
        glColorMask(GL_FALSE,GL_FALSE,GL_FALSE,GL_FALSE);
        glEnable(GL_POLYGON_OFFSET_FILL);glPolygonOffset(1.5f,2.0f);
        glMatrixMode(GL_PROJECTION);glPushMatrix();
        glMatrixMode(GL_MODELVIEW);glPushMatrix();
        const glm::vec3 sun=glm::normalize(glm::vec3(-0.42f,0.64f,-0.58f));
        const float radii[]={24.0f,60.0f,130.0f};
        for(int i=0;i<3;++i){
            const float radius=radii[i];
            const glm::vec3 right = glm::normalize(glm::cross(-sun, glm::vec3(0,1,0)));
            const glm::vec3 up = glm::normalize(glm::cross(right, -sun));
            const float texel = 2.0f * radius / resolution;
            const float x = glm::dot(camera, right);
            const float y = glm::dot(camera, up);
            const glm::vec3 center = camera
                + right * (std::round(x / texel) * texel - x)
                + up * (std::round(y / texel) * texel - y);
            auto view=glm::lookAt(center+sun*180.0f,center,glm::vec3(0,1,0));
            auto projection=glm::ortho(-radius,radius,-radius,radius,0.1f,360.0f);
            matrices[i]=projection*view;
            attach(0x8D40,0x8D00,GL_TEXTURE_2D,textures[i],0);
            glClear(GL_DEPTH_BUFFER_BIT);
            glMatrixMode(GL_PROJECTION);glLoadMatrixf(glm::value_ptr(projection));
            glMatrixMode(GL_MODELVIEW);glLoadMatrixf(glm::value_ptr(view));
            if(worldGeometry.buffer)worldGeometry.draw();else if(list)glCallList(list);
        }
        glMatrixMode(GL_MODELVIEW);glPopMatrix();
        glMatrixMode(GL_PROJECTION);glPopMatrix();glMatrixMode(GL_MODELVIEW);
        bind(0x8D40,hdrActive?hdrTarget.fbo:0);
        glPopAttrib();
        return true;
    }

    void uniforms(GLuint program,bool enabled){
        using Active=void (APIENTRY*)(GLenum);
        using Location=GLint (APIENTRY*)(GLuint,const char*);
        using Int=void (APIENTRY*)(GLint,GLint);
        using Float=void (APIENTRY*)(GLint,GLfloat);
        using Matrix=void (APIENTRY*)(GLint,GLsizei,GLboolean,const GLfloat*);
        auto active=WorldLighting::proc<Active>("glActiveTexture");
        auto loc=WorldLighting::proc<Location>("glGetUniformLocation");
        auto integer=WorldLighting::proc<Int>("glUniform1i");
        auto scalar=WorldLighting::proc<Float>("glUniform1f");
        auto matrix=WorldLighting::proc<Matrix>("glUniformMatrix4fv");
        if(!active||!loc||!integer||!scalar||!matrix)return;
        integer(loc(program,"shadowsEnabled"),enabled?1:0);
        if(!enabled)return;
        const char* samplers[]={"shadow0","shadow1","shadow2"};
        const char* transforms[]={"light0","light1","light2"};
        for(int i=0;i<3;++i){
            active(0x84C1+i);glBindTexture(GL_TEXTURE_2D,textures[i]);
            integer(loc(program,samplers[i]),i+1);
            matrix(loc(program,transforms[i]),1,GL_FALSE,glm::value_ptr(matrices[i]));
        }
        scalar(loc(program,"shadowTexel"),1.0f/resolution);
        active(0x84C0);
    }

    void shutdown(){
        if(fbo&&release)release(1,&fbo);
        glDeleteTextures(3,textures);
        fbo=0;for(auto& tex:textures)tex=0;
        ready=attempted=false;
    }
};

CascadedShadows cascadedShadows;

void configureWorldTexture() {
    using GenerateMipmap = void (APIENTRY*)(GLenum);
    const auto generate = reinterpret_cast<GenerateMipmap>(glfwGetProcAddress("glGenerateMipmap"));
    if (!generate) return;
    generate(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    const auto* extensions = reinterpret_cast<const char*>(glGetString(GL_EXTENSIONS));
    if (extensions && std::strstr(extensions, "GL_EXT_texture_filter_anisotropic")) {
        GLfloat maximum = 1.0f;
        glGetFloatv(0x84FF, &maximum);
        glTexParameterf(GL_TEXTURE_2D, 0x84FE, (std::min)(maximum, 8.0f));
    }
}



} 

Renderer::~Renderer() {
    
    
}

bool Renderer::loadGameModels() {
    const bool arctic = arcticModel_.load(assetPath("models/player/arctic.mdl"));
    const bool gsg9 = gsg9Model_.load(assetPath("models/player/gsg9.mdl"));
    const bool deagle = deagleViewModel_.load(assetPath("models/weapons/v_deagle.mdl"));
    const bool deaglePlayer = deaglePlayerModel_.load(assetPath("models/weapons/p_deagle.mdl"));
    const bool ak47 = ak47ViewModel_.load(assetPath("models/weapons/v_ak47.mdl"));
    const bool ak47Player = ak47PlayerModel_.load(assetPath("models/weapons/p_ak47.mdl"));
    const bool ak47World = ak47WorldModel_.load(assetPath("models/weapons/w_ak47.mdl"));
    const bool knife = knifeViewModel_.load(assetPath("models/weapons/v_knife.mdl"));
    const bool knifePlayer = knifePlayerModel_.load(assetPath("models/weapons/p_knife.mdl"));

    clearMdlTextures(arcticTextures_);
    clearMdlTextures(gsg9Textures_);
    clearMdlTextures(deagleTextures_);
    clearMdlTextures(deaglePlayerTextures_);
    clearMdlTextures(ak47Textures_);
    clearMdlTextures(ak47PlayerTextures_);
    clearMdlTextures(ak47WorldTextures_);
    clearMdlTextures(knifeTextures_);
    clearMdlTextures(knifePlayerTextures_);

    if (arctic) uploadMdlTextures(arcticModel_, arcticTextures_);
    if (gsg9) uploadMdlTextures(gsg9Model_, gsg9Textures_);
    if (deagle) uploadMdlTextures(deagleViewModel_, deagleTextures_);
    if (deaglePlayer) uploadMdlTextures(deaglePlayerModel_, deaglePlayerTextures_);
    if (ak47) uploadMdlTextures(ak47ViewModel_, ak47Textures_);
    if (ak47Player) uploadMdlTextures(ak47PlayerModel_, ak47PlayerTextures_);
    if (ak47World) uploadMdlTextures(ak47WorldModel_, ak47WorldTextures_);
    if (knife) uploadMdlTextures(knifeViewModel_, knifeTextures_);
    if (knifePlayer) uploadMdlTextures(knifePlayerModel_, knifePlayerTextures_);
    return arctic && gsg9 && deagle && deaglePlayer && ak47 && ak47Player && ak47World && knife && knifePlayer;
}

void Renderer::uploadMdlTextures(const GoldSrcMdl& model, std::vector<unsigned int>& ids) {
    ids.assign(model.textures().size(), 0u);
    for (std::size_t i = 0; i < model.textures().size(); ++i) {
        const auto& texture = model.textures()[i];
        if (texture.width <= 0 || texture.height <= 0 || texture.rgba.empty()) continue;
        GLuint id = 0;
        glGenTextures(1, &id);
        glBindTexture(GL_TEXTURE_2D, id);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, texture.width, texture.height, 0,
                     GL_RGBA, GL_UNSIGNED_BYTE, texture.rgba.data());
        configureWorldTexture();
        ids[i] = id;
    }
    glBindTexture(GL_TEXTURE_2D, 0);
}

void Renderer::clearMdlTextures(std::vector<unsigned int>& ids) {
    for (const auto id : ids) {
        if (id != 0u) {
            const GLuint glId = static_cast<GLuint>(id);
            glDeleteTextures(1, &glId);
        }
    }
    ids.clear();
}

void Renderer::drawMdl(const GoldSrcMdl& model, const std::vector<unsigned int>& textureIds,
                       int sequence, float timeSeconds, float scale) const {
    if (!model.loaded()) return;
    const auto pose = model.samplePose(sequence, timeSeconds);
    if (pose.empty()) return;

    glDisable(GL_CULL_FACE);
    GLfloat modelTint[4]; glGetFloatv(GL_CURRENT_COLOR, modelTint);
    for (const auto& mesh : model.meshes()) {
        bool textured = mesh.textureIndex >= 0
            && static_cast<std::size_t>(mesh.textureIndex) < textureIds.size()
            && textureIds[static_cast<std::size_t>(mesh.textureIndex)] != 0u;
        bool masked = false;
        if (mesh.textureIndex >= 0 && static_cast<std::size_t>(mesh.textureIndex) < model.textures().size()) {
            masked = model.textures()[static_cast<std::size_t>(mesh.textureIndex)].masked;
        }

        if (textured) {
            glColor4fv(modelTint);
            glEnable(GL_TEXTURE_2D);
            glBindTexture(GL_TEXTURE_2D, textureIds[static_cast<std::size_t>(mesh.textureIndex)]);
        } else {
            glDisable(GL_TEXTURE_2D);
            glColor3f(0.72f*modelTint[0], 0.72f*modelTint[1], 0.72f*modelTint[2]);
        }
        if (masked) {
            glEnable(GL_ALPHA_TEST);
            glAlphaFunc(GL_GREATER, 0.5f);
        } else {
            glDisable(GL_ALPHA_TEST);
        }

        glBegin(GL_TRIANGLES);
        for (const auto& vertex : mesh.triangles) {
            glm::vec3 source = vertex.position;
            if (static_cast<std::size_t>(vertex.bone) < pose.size()) {
                source = pose[static_cast<std::size_t>(vertex.bone)].transformPoint(vertex.position);
            }
            
            
            const glm::vec3 engine(-source.y * scale, source.z * scale, -source.x * scale);
            if (textured) glTexCoord2f(vertex.uv.x, vertex.uv.y);
            glVertex3f(engine.x, engine.y, engine.z);
        }
        glEnd();
    }
    glDisable(GL_ALPHA_TEST);
    glDisable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, 0);
    glColor3f(1.0f, 1.0f, 1.0f);
}

void Renderer::finish3D() { hdrTarget.finish(); }

void Renderer::begin3D(int width, int height, float fov, const glm::vec3& cameraPosition, float yaw, float pitch) {
    hdrActive = hdrTarget.begin(width,height);
    cameraPosition_ = cameraPosition;
    cameraYaw_ = yaw;
    cameraPitch_ = pitch;
    glViewport(0, 0, width, height);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE);
    glHint(GL_PERSPECTIVE_CORRECTION_HINT, GL_NICEST);
    glClearColor(0.055f, 0.060f, 0.065f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    const float aspect = height > 0 ? static_cast<float>(width) / static_cast<float>(height) : 1.0f;
    const float nearPlane = 0.05f;
    const float farPlane = 320.0f;
    const float top = std::tan(fov * 0.5f * 0.01745329251994329577f) * nearPlane;
    const float right = top * aspect;

    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glFrustum(-right, right, -top, top, nearPlane, farPlane);

    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glRotatef(-pitch, 1.0f, 0.0f, 0.0f);
    glRotatef(yaw, 0.0f, 1.0f, 0.0f);
    glTranslatef(-cameraPosition.x, -cameraPosition.y, -cameraPosition.z);
}

void Renderer::ensureMapTextures(const Map& map) {
    if (cachedMap_ == &map && mapTextureIds_.size() == map.textures().size()) return;
    clearWorldDisplayList();
    clearMapTextures();
    cachedMap_ = &map;
    mapTextureIds_.assign(map.textures().size(), 0u);

    for (std::size_t i = 0; i < map.textures().size(); ++i) {
        const auto& texture = map.textures()[i];
        if (texture.width <= 0 || texture.height <= 0 || texture.rgba.empty()) continue;

        GLuint id = 0;
        glGenTextures(1, &id);
        glBindTexture(GL_TEXTURE_2D, id);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, texture.width, texture.height, 0, GL_RGBA, GL_UNSIGNED_BYTE, texture.rgba.data());
        configureWorldTexture();
        mapTextureIds_[i] = id;
    }
    glBindTexture(GL_TEXTURE_2D, 0);
}

void Renderer::drawSkybox(const Map& map) const {
    (void)map;
    const float r = 240.0f;
    const glm::vec3 c = cameraPosition_;

    glDisable(GL_TEXTURE_2D);
    glDisable(GL_CULL_FACE);
    glDepthMask(GL_FALSE);
    glDisable(GL_DEPTH_TEST);

    const auto vertex = [](float x, float y, float z, float cr, float cg, float cb) {
        glColor3f(cr, cg, cb);
        glVertex3f(x, y, z);
    };

    const float horizonR = 0.76f, horizonG = 0.79f, horizonB = 0.80f;
    const float topR = 0.25f, topG = 0.48f, topB = 0.75f;
    const float lowR = 0.76f, lowG = 0.69f, lowB = 0.56f;

    
    
    
    glBegin(GL_QUADS);
    
    vertex(c.x-r, c.y-r, c.z-r, horizonR, horizonG, horizonB); vertex(c.x+r, c.y-r, c.z-r, horizonR, horizonG, horizonB);
    vertex(c.x+r, c.y+r, c.z-r, topR, topG, topB); vertex(c.x-r, c.y+r, c.z-r, topR, topG, topB);
    
    vertex(c.x+r, c.y-r, c.z+r, horizonR, horizonG, horizonB); vertex(c.x-r, c.y-r, c.z+r, horizonR, horizonG, horizonB);
    vertex(c.x-r, c.y+r, c.z+r, topR, topG, topB); vertex(c.x+r, c.y+r, c.z+r, topR, topG, topB);
    
    vertex(c.x-r, c.y-r, c.z+r, horizonR, horizonG, horizonB); vertex(c.x-r, c.y-r, c.z-r, horizonR, horizonG, horizonB);
    vertex(c.x-r, c.y+r, c.z-r, topR, topG, topB); vertex(c.x-r, c.y+r, c.z+r, topR, topG, topB);
    
    vertex(c.x+r, c.y-r, c.z-r, horizonR, horizonG, horizonB); vertex(c.x+r, c.y-r, c.z+r, horizonR, horizonG, horizonB);
    vertex(c.x+r, c.y+r, c.z+r, topR, topG, topB); vertex(c.x+r, c.y+r, c.z-r, topR, topG, topB);
    
    vertex(c.x-r, c.y+r, c.z-r, topR, topG, topB); vertex(c.x+r, c.y+r, c.z-r, topR, topG, topB);
    vertex(c.x+r, c.y+r, c.z+r, topR, topG, topB); vertex(c.x-r, c.y+r, c.z+r, topR, topG, topB);
    
    vertex(c.x-r, c.y-r, c.z+r, horizonR, horizonG, horizonB); vertex(c.x+r, c.y-r, c.z+r, horizonR, horizonG, horizonB);
    vertex(c.x+r, c.y-r, c.z-r, horizonR, horizonG, horizonB); vertex(c.x-r, c.y-r, c.z-r, horizonR, horizonG, horizonB);
    glEnd();

    
    
    const glm::vec3 sunDir = glm::normalize(glm::vec3(-0.42f, 0.64f, -0.58f));
    const glm::vec3 sunPos = c + sunDir * (r * 0.82f);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    glPointSize(34.0f);
    glColor4f(1.0f, 0.78f, 0.28f, 0.22f);
    glBegin(GL_POINTS); glVertex3f(sunPos.x, sunPos.y, sunPos.z); glEnd();
    glPointSize(13.0f);
    glColor4f(1.0f, 0.90f, 0.62f, 0.95f);
    glBegin(GL_POINTS); glVertex3f(sunPos.x, sunPos.y, sunPos.z); glEnd();
    glPointSize(1.0f);
    glDisable(GL_BLEND);

    glColor3f(1.0f, 1.0f, 1.0f);
    glDepthMask(GL_TRUE);
    glEnable(GL_DEPTH_TEST);
}

void Renderer::ensureWorldDisplayList(const Map& map) {
    ensureMapTextures(map);
    if (worldDisplayList_ != 0u || worldGeometry.buffer != 0u || map.surfaces().empty()) return;

    worldLighting.init();
    const glm::vec3 sunDirection = glm::normalize(glm::vec3(-0.42f, 0.64f, -0.58f));
    std::map<GLuint, std::vector<WorldVertex>> groups;
    for (const auto& surface : map.surfaces()) {
        if (surface.sky || surface.vertices.size() < 3) continue;
        const bool textured = surface.textureIndex >= 0
            && static_cast<std::size_t>(surface.textureIndex) < mapTextureIds_.size()
            && mapTextureIds_[static_cast<std::size_t>(surface.textureIndex)] != 0u;
        const GLuint texture = textured ? mapTextureIds_[static_cast<std::size_t>(surface.textureIndex)] : 0u;
        const float sun = 0.76f + 0.24f * (std::max)(0.0f, glm::dot(surface.normal, sunDirection));
        const float light = (std::clamp)(surface.light * (worldLighting.program ? 1.0f : sun), 0.12f, 1.12f);
        const glm::vec3 color = (textured ? glm::vec3(1.02f, 0.99f, 0.93f) : fallbackColor(surface.textureName)) * light;
        auto& vertices = groups[texture];
        for (std::size_t i = 1; i + 1 < surface.vertices.size(); ++i) {
            for (const auto index : {std::size_t(0), i, i+1}) {
                const auto& v = surface.vertices[index];
                vertices.push_back({{v.position.x,v.position.y,v.position.z},
                    {surface.normal.x,surface.normal.y,surface.normal.z},
                    {v.uv.x,v.uv.y},{color.r,color.g,color.b,1.0f}});
            }
        }
    }

    if (worldGeometry.upload(groups)) return;

    const GLuint list = glGenLists(1);
    if (!list) return;
    worldDisplayList_ = list;
    glNewList(list, GL_COMPILE);
    for (const auto& [texture, vertices] : groups) {
        if (texture) glEnable(GL_TEXTURE_2D); else glDisable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, texture ? texture : worldLighting.white);
        glBegin(GL_TRIANGLES);
        for (const auto& v : vertices) {
            glColor4fv(v.color);
            glNormal3fv(v.normal);
            glTexCoord2fv(v.uv);
            glVertex3fv(v.position);
        }
        glEnd();
    }
    glDisable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, 0);
    glEndList();
}

static bool sunShadowsEnabled = true;
void Renderer::setGraphicsEffects(bool ssao, bool bloom, bool fxaa, bool shadows) {
    hdrTarget.ssao=ssao; hdrTarget.bloom=bloom; hdrTarget.fxaa=fxaa; sunShadowsEnabled=shadows;
}
void Renderer::drawWorld(const Map& map, bool flashlight) {
    drawSkybox(map);

    if (!map.surfaces().empty()) {
        ensureWorldDisplayList(map);
        glColor3f(1.0f, 1.0f, 1.0f);
        if (worldDisplayList_ != 0u || worldGeometry.buffer != 0u) {
            if (worldLighting.program) {
                const bool shadows = sunShadowsEnabled && cascadedShadows.render(cameraPosition_, worldDisplayList_);
                worldLighting.use(worldLighting.program);
                cascadedShadows.uniforms(worldLighting.program, shadows);
                using Location = GLint (APIENTRY*)(GLuint,const char*);
                using Uniform = void (APIENTRY*)(GLint,GLint);
                auto location=WorldLighting::proc<Location>("glGetUniformLocation");
                auto uniform=WorldLighting::proc<Uniform>("glUniform1i");
                if(location&&uniform) {
                    uniform(location(worldLighting.program,"hdr"),hdrActive?1:0);
                    uniform(location(worldLighting.program,"flashlightEnabled"),flashlight?1:0);
                }
            }
            if (worldGeometry.buffer) worldGeometry.draw();
            else glCallList(static_cast<GLuint>(worldDisplayList_));
            if (worldLighting.program) worldLighting.use(0);
        }
        glDisable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, 0);
        return;
    }

    glDisable(GL_TEXTURE_2D);
    glColor3f(0.15f, 0.17f, 0.18f);
    glBegin(GL_QUADS);
    glVertex3f(-50.0f, -0.01f, -50.0f);
    glVertex3f(50.0f, -0.01f, -50.0f);
    glVertex3f(50.0f, -0.01f, 50.0f);
    glVertex3f(-50.0f, -0.01f, 50.0f);
    glEnd();

    for (const auto& box : map.boxes()) drawCube(box.center, box.size, box.color);
}

void Renderer::drawPlayers(const ServerSnapshotPacket& snapshot, std::uint32_t localPlayerId, bool includeLocalPlayer) const {
    const float now = static_cast<float>(glfwGetTime());
    for (std::uint8_t i = 0; i < snapshot.playerCount; ++i) {
        const auto& player = snapshot.players[i];
        const glm::vec3 pos(player.position.x, player.position.y, player.position.z);

        if (!player.alive) {
            if (player.weapon == static_cast<std::uint8_t>(WeaponId::AK47) && ak47WorldModel_.loaded()) {
                glPushMatrix();
                glTranslatef(pos.x, pos.y + 0.08f, pos.z);
                glRotatef(-player.yaw, 0.0f, 1.0f, 0.0f);
                glRotatef(90.0f, 0.0f, 0.0f, 1.0f);
                drawMdl(ak47WorldModel_, ak47WorldTextures_, 0, now, 1.0f / 32.0f);
                glPopMatrix();
            }
            continue;
        }
        if (player.id == localPlayerId && !includeLocalPlayer) continue;
        const float horizontalSpeed = std::sqrt(player.velocity.x * player.velocity.x + player.velocity.z * player.velocity.z);
        const GoldSrcMdl& model = player.team == 1 ? arcticModel_ : gsg9Model_;
        const auto& textures = player.team == 1 ? arcticTextures_ : gsg9Textures_;

        if (model.loaded()) {
            int sequence = model.sequenceIndex(player.ducked ? (horizontalSpeed > 0.18f ? "crouch_walk" : "crouch_idle") : (horizontalSpeed > 4.0f ? "run" : horizontalSpeed > 0.18f ? "walk" : "idle1"));
            const bool crouchFallback = player.ducked && sequence < 0;
            if (sequence < 0) sequence = model.sequenceIndex(horizontalSpeed > 0.18f ? "run" : "idle1");
            if (sequence < 0) sequence = 0;
            glPushMatrix();
            
            
            glTranslatef(pos.x, pos.y + (36.0f / 32.0f) * (crouchFallback ? 0.73f : 1.0f), pos.z);
            if (crouchFallback) glScalef(1.0f, 0.73f, 1.0f);
            glRotatef(-player.yaw, 0.0f, 1.0f, 0.0f);
            glColor3f(0.48f, 0.48f, 0.48f);
            drawMdl(model, textures, sequence, now * (horizontalSpeed > 0.18f ? glm::clamp(horizontalSpeed / 4.0f, 0.55f, 1.35f) : 1.0f), 1.0f / 32.0f);
            glPopMatrix();
        } else {
            const glm::vec3 teamColor = player.team == 1 ? glm::vec3(0.62f, 0.54f, 0.36f) : glm::vec3(0.34f, 0.47f, 0.57f);
            drawCube(pos + glm::vec3(0.0f, 0.85f, 0.0f), glm::vec3(0.60f, 1.30f, 0.60f), teamColor);
            drawCube(pos + glm::vec3(0.0f, 1.58f, 0.0f), glm::vec3(0.42f), teamColor * 0.92f);
        }
    }
}

int Renderer::viewModelSequence(WeaponId weapon, ViewModelAction action) const {
    const GoldSrcMdl* model = &deagleViewModel_;
    if (weapon == WeaponId::Knife) model = &knifeViewModel_;
    else if (weapon == WeaponId::AK47) model = &ak47ViewModel_;
    if (!model->loaded()) return -1;

    const char* name = nullptr;
    if (weapon == WeaponId::Knife) {
        switch (action) {
            case ViewModelAction::Deploy: name = "draw"; break;
            case ViewModelAction::Slash:  name = "midslash1"; break;
            case ViewModelAction::Stab:   name = "stab"; break;
            default:                      name = "idle"; break;
        }
    } else if (weapon == WeaponId::AK47) {
        switch (action) {
            case ViewModelAction::Deploy: name = "draw"; break;
            case ViewModelAction::Fire:   name = "shoot1"; break;
            case ViewModelAction::Reload: name = "reload"; break;
            default:                      name = "idle1"; break;
        }
    } else {
        switch (action) {
            case ViewModelAction::Deploy: name = "draw"; break;
            case ViewModelAction::Fire:   name = "shoot1"; break;
            case ViewModelAction::Reload: name = "reload"; break;
            default:                      name = "idle1"; break;
        }
    }
    int sequence = model->sequenceIndex(name);
    if (sequence < 0) sequence = 0;
    return sequence;
}

float Renderer::viewModelActionDuration(WeaponId weapon, ViewModelAction action) const {
    const GoldSrcMdl& model = weapon == WeaponId::Knife ? knifeViewModel_
        : (weapon == WeaponId::AK47 ? ak47ViewModel_ : deagleViewModel_);
    const int sequence = viewModelSequence(weapon, action);
    return sequence >= 0 ? model.sequenceDuration(sequence) : 0.0f;
}

void Renderer::drawViewWeapon(WeaponId weapon, const ViewModelPlayback& playback, bool leftHand) const {
    glClear(GL_DEPTH_BUFFER_BIT);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();
    const GoldSrcMdl& model = weapon == WeaponId::Knife ? knifeViewModel_
        : (weapon == WeaponId::AK47 ? ak47ViewModel_ : deagleViewModel_);
    const auto& textures = weapon == WeaponId::Knife ? knifeTextures_
        : (weapon == WeaponId::AK47 ? ak47Textures_ : deagleTextures_);
    const bool nativeLeftHand = model.loaded() && (weapon == WeaponId::AK47 || weapon == WeaponId::Deagle);
    if (leftHand != nativeLeftHand) glScalef(-1.0f, 1.0f, 1.0f);

    if (model.loaded()) {
        const int sequence = viewModelSequence(weapon, playback.action);
        drawMdl(model, textures, sequence < 0 ? 0 : sequence, playback.elapsed, 1.0f / 32.0f);
    } else {
        glDisable(GL_TEXTURE_2D);
        const bool attacking = playback.action == ViewModelAction::Fire || playback.action == ViewModelAction::Slash || playback.action == ViewModelAction::Stab;
        if (weapon == WeaponId::Knife) {
            drawCube(glm::vec3(0.34f, -0.40f, -0.78f), glm::vec3(0.12f, 0.18f, 0.40f), glm::vec3(0.24f, 0.19f, 0.14f));
            const float slash = attacking ? 0.14f : 0.0f;
            glPushMatrix();
            glRotatef(playback.action == ViewModelAction::Slash ? -22.0f : (playback.action == ViewModelAction::Stab ? 18.0f : 0.0f), 0.0f, 0.0f, 1.0f);
            drawCube(glm::vec3(0.20f + slash, -0.18f, -1.04f), glm::vec3(0.055f, 0.055f, 0.78f), glm::vec3(0.70f, 0.72f, 0.70f));
            glPopMatrix();
        } else {
            const float kick = playback.action == ViewModelAction::Fire ? 0.08f : 0.0f;
            drawCube(glm::vec3(0.36f, -0.36f, -0.92f + kick), glm::vec3(0.20f, 0.19f, 0.72f), glm::vec3(0.15f, 0.16f, 0.17f));
            drawCube(glm::vec3(0.36f, -0.28f, -1.28f + kick), glm::vec3(0.08f, 0.08f, 0.36f), glm::vec3(0.10f, 0.11f, 0.12f));
            drawCube(glm::vec3(0.28f, -0.47f, -0.82f + kick), glm::vec3(0.11f, 0.30f, 0.14f), glm::vec3(0.24f, 0.20f, 0.15f));
        }
    }

    glPopMatrix();
}

void Renderer::drawEffects(const EffectsSystem& effects) const {
    glDisable(GL_TEXTURE_2D);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    
    
    for (const auto& decal : effects.bulletDecals()) {
        glm::vec3 normal = decal.normal;
        if (glm::length(normal) < 0.0001f) normal = glm::vec3(0.0f, 1.0f, 0.0f);
        normal = glm::normalize(normal);
        const glm::vec3 helper = std::abs(normal.y) < 0.92f ? glm::vec3(0.0f, 1.0f, 0.0f) : glm::vec3(1.0f, 0.0f, 0.0f);
        const glm::vec3 tangent = glm::normalize(glm::cross(helper, normal));
        const glm::vec3 bitangent = glm::normalize(glm::cross(normal, tangent));
        const glm::vec3 center = decal.position + normal * 0.004f;
        glColor4f(0.055f, 0.045f, 0.035f, 0.88f);
        glBegin(GL_TRIANGLE_FAN);
        glVertex3f(center.x, center.y, center.z);
        constexpr int segments = 10;
        for (int i = 0; i <= segments; ++i) {
            const float a = static_cast<float>(i) / static_cast<float>(segments) * 6.28318530718f;
            const float irregular = 0.82f + 0.18f * std::sin(a * 3.0f + decal.position.x * 7.0f);
            const glm::vec3 p = center + (tangent * std::cos(a) + bitangent * std::sin(a)) * (decal.size * irregular);
            glVertex3f(p.x, p.y, p.z);
        }
        glEnd();
    }

    
    
    for (const auto& particle : effects.bloodParticles()) {
        const float life = 1.0f - (std::clamp)(particle.age / particle.lifetime, 0.0f, 1.0f);
        glPointSize(particle.size);
        glColor4f(0.55f, 0.015f, 0.01f, life);
        glBegin(GL_POINTS);
        glVertex3f(particle.position.x, particle.position.y, particle.position.z);
        glEnd();
    }
    glPointSize(1.0f);
    glDisable(GL_BLEND);
    glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
}

void Renderer::drawCrosshair(int width, int height, WeaponId weapon, float spreadDegrees, float sizeScale, const glm::vec3& color) const {
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(0.0, width, height, 0.0, -1.0, 1.0);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_TEXTURE_2D);

    const float cx = width * 0.5f;
    const float cy = height * 0.5f;
    sizeScale = (std::clamp)(sizeScale, 0.5f, 3.0f);
    const float baseGap = (weapon == WeaponId::Deagle ? 5.0f : (weapon == WeaponId::AK47 ? 6.0f : 4.0f)) * sizeScale;
    const float gap = baseGap + (std::clamp)(spreadDegrees, 0.0f, 4.0f) * 3.0f;
    const float length = (weapon == WeaponId::Deagle ? 9.0f : (weapon == WeaponId::AK47 ? 10.0f : 8.0f)) * sizeScale;

    auto drawLines = [&](float offset, float lineWidth, float r, float g, float b) {
        glColor3f(r, g, b);
        glLineWidth(lineWidth);
        glBegin(GL_LINES);
        glVertex2f(cx - gap - length, cy + offset); glVertex2f(cx - gap, cy + offset);
        glVertex2f(cx + gap, cy + offset); glVertex2f(cx + gap + length, cy + offset);
        glVertex2f(cx + offset, cy - gap - length); glVertex2f(cx + offset, cy - gap);
        glVertex2f(cx + offset, cy + gap); glVertex2f(cx + offset, cy + gap + length);
        glEnd();
    };

    
    
    drawLines(0.0f, 3.0f, 0.02f, 0.08f, 0.02f);
    drawLines(0.0f, 1.0f, color.r, color.g, color.b);

    glLineWidth(1.0f);
    glColor3f(1.0f, 1.0f, 1.0f);
    glMatrixMode(GL_MODELVIEW);
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glEnable(GL_DEPTH_TEST);
}

void Renderer::drawFlashlightOverlay(int width, int height, bool enabled) const {
    if (!enabled) return;
    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity(); glOrtho(0.0, width, height, 0.0, -1.0, 1.0);
    glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();
    glDisable(GL_DEPTH_TEST); glDisable(GL_TEXTURE_2D); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    const float cx=width*0.5f, cy=height*0.5f;
    for (int ring=8; ring>=1; --ring) {
        const float radius=(120.0f + ring*28.0f); const float a=0.010f + (9-ring)*0.004f;
        glColor4f(0.92f,0.95f,0.78f,a); glBegin(GL_TRIANGLE_FAN); glVertex2f(cx,cy);
        for(int i=0;i<=48;++i){ float ang=6.2831853f*i/48.0f; glVertex2f(cx+std::cos(ang)*radius,cy+std::sin(ang)*radius); } glEnd();
    }
    glDisable(GL_BLEND); glColor4f(1,1,1,1); glMatrixMode(GL_MODELVIEW); glPopMatrix(); glMatrixMode(GL_PROJECTION); glPopMatrix(); glMatrixMode(GL_MODELVIEW); glEnable(GL_DEPTH_TEST);
}

unsigned int Renderer::loadBmpTexture(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return 0u;

    BmpFileHeader fh{};
    BmpInfoHeader ih{};
    in.read(reinterpret_cast<char*>(&fh), sizeof(fh));
    in.read(reinterpret_cast<char*>(&ih), sizeof(ih));
    if (!in || fh.type != 0x4D42 || ih.planes != 1 || ih.compression != 0 || ih.width <= 0 || ih.height == 0) return 0u;
    if (ih.bitsPerPixel != 8 && ih.bitsPerPixel != 24 && ih.bitsPerPixel != 32) return 0u;

    const int width = ih.width;
    const int height = std::abs(ih.height);
    const bool bottomUp = ih.height > 0;
    std::vector<std::array<std::uint8_t, 4>> palette;
    if (ih.bitsPerPixel == 8) {
        const std::uint32_t colors = ih.colorsUsed ? ih.colorsUsed : 256u;
        palette.resize(colors);
        for (std::uint32_t i = 0; i < colors; ++i) {
            std::uint8_t bgra[4]{};
            in.read(reinterpret_cast<char*>(bgra), 4);
            if (!in) return 0u;
            palette[i] = {bgra[2], bgra[1], bgra[0], 255u};
        }
    }

    in.seekg(static_cast<std::streamoff>(fh.pixelOffset), std::ios::beg);
    const int bytesPerPixel = ih.bitsPerPixel / 8;
    const std::size_t rowBytesRaw = static_cast<std::size_t>(width) * static_cast<std::size_t>(bytesPerPixel);
    const std::size_t rowStride = (rowBytesRaw + 3u) & ~3u;
    std::vector<std::uint8_t> row(rowStride);
    std::vector<std::uint8_t> rgba(static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4u);

    for (int rowIndex = 0; rowIndex < height; ++rowIndex) {
        in.read(reinterpret_cast<char*>(row.data()), static_cast<std::streamsize>(row.size()));
        if (!in) return 0u;
        const int y = bottomUp ? (height - 1 - rowIndex) : rowIndex;
        for (int x = 0; x < width; ++x) {
            auto* dst = &rgba[(static_cast<std::size_t>(y) * width + x) * 4u];
            if (ih.bitsPerPixel == 8) {
                const std::uint8_t index = row[static_cast<std::size_t>(x)];
                const auto color = index < palette.size() ? palette[index] : std::array<std::uint8_t,4>{0,0,0,255};
                std::memcpy(dst, color.data(), 4u);
            } else {
                const std::size_t src = static_cast<std::size_t>(x) * bytesPerPixel;
                dst[0] = row[src + 2u];
                dst[1] = row[src + 1u];
                dst[2] = row[src + 0u];
                dst[3] = ih.bitsPerPixel == 32 ? row[src + 3u] : 255u;
            }
        }
    }

    GLuint id = 0;
    glGenTextures(1, &id);
    glBindTexture(GL_TEXTURE_2D, id);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
    glBindTexture(GL_TEXTURE_2D, 0);
    return id;
}

void Renderer::releaseTexture(unsigned int texture) {
    if (texture == 0u) return;
    const GLuint id = static_cast<GLuint>(texture);
    glDeleteTextures(1, &id);
}

void Renderer::clearWorldDisplayList() {
    worldGeometry.clear();
    if (worldDisplayList_ != 0u) {
        glDeleteLists(static_cast<GLuint>(worldDisplayList_), 1);
        worldDisplayList_ = 0u;
    }
}

void Renderer::clearMapTextures() {
    clearWorldDisplayList();
    for (const auto id : mapTextureIds_) {
        if (id != 0u) {
            const GLuint glId = static_cast<GLuint>(id);
            glDeleteTextures(1, &glId);
        }
    }
    mapTextureIds_.clear();
    cachedMap_ = nullptr;
}

void Renderer::shutdown() {
    cascadedShadows.shutdown();
    hdrTarget.shutdown();
    worldLighting.shutdown();
    clearWorldDisplayList();
    clearMapTextures();
    clearMdlTextures(arcticTextures_);
    clearMdlTextures(gsg9Textures_);
    clearMdlTextures(deagleTextures_);
    clearMdlTextures(deaglePlayerTextures_);
    clearMdlTextures(ak47Textures_);
    clearMdlTextures(ak47PlayerTextures_);
    clearMdlTextures(ak47WorldTextures_);
    clearMdlTextures(knifeTextures_);
    clearMdlTextures(knifePlayerTextures_);
}

glm::vec3 Renderer::fallbackColor(const std::string& name) {
    const auto lowerName = [&]() {
        std::string s = name;
        std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return s;
    }();
    if (lowerName.find("sand") != std::string::npos) return glm::vec3(0.60f, 0.50f, 0.34f);
    if (lowerName.find("crate") != std::string::npos || lowerName.find("crte") != std::string::npos) return glm::vec3(0.38f, 0.31f, 0.21f);
    if (lowerName.find("road") != std::string::npos) return glm::vec3(0.33f, 0.30f, 0.25f);
    if (lowerName.find("black") != std::string::npos) return glm::vec3(0.05f);
    if (lowerName.find("white") != std::string::npos) return glm::vec3(0.78f);
    const std::size_t hash = std::hash<std::string>{}(lowerName);
    const float r = 0.28f + static_cast<float>((hash >> 0u) & 0xffu) / 255.0f * 0.16f;
    const float g = 0.28f + static_cast<float>((hash >> 8u) & 0xffu) / 255.0f * 0.16f;
    const float b = 0.28f + static_cast<float>((hash >> 16u) & 0xffu) / 255.0f * 0.12f;
    return glm::vec3(r, g, b);
}

void Renderer::drawCube(const glm::vec3& center, const glm::vec3& size, const glm::vec3& color) {
    const glm::vec3 h = size * 0.5f;
    const float x0 = center.x - h.x, x1 = center.x + h.x;
    const float y0 = center.y - h.y, y1 = center.y + h.y;
    const float z0 = center.z - h.z, z1 = center.z + h.z;

    glColor3f(color.r, color.g, color.b);
    glBegin(GL_QUADS);
    glVertex3f(x0,y1,z0); glVertex3f(x0,y1,z1); glVertex3f(x1,y1,z1); glVertex3f(x1,y1,z0);
    glVertex3f(x0,y0,z0); glVertex3f(x1,y0,z0); glVertex3f(x1,y0,z1); glVertex3f(x0,y0,z1);
    glVertex3f(x0,y0,z1); glVertex3f(x1,y0,z1); glVertex3f(x1,y1,z1); glVertex3f(x0,y1,z1);
    glVertex3f(x0,y0,z0); glVertex3f(x0,y1,z0); glVertex3f(x1,y1,z0); glVertex3f(x1,y0,z0);
    glVertex3f(x1,y0,z0); glVertex3f(x1,y1,z0); glVertex3f(x1,y1,z1); glVertex3f(x1,y0,z1);
    glVertex3f(x0,y0,z0); glVertex3f(x0,y0,z1); glVertex3f(x0,y1,z1); glVertex3f(x0,y1,z0);
    glEnd();
}

} 
