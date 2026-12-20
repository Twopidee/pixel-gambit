#pragma once
// Scene: one directional light, planar shadow mask, 4 point lights. Alpha carries "glow" to the post pass.
static const char* SCENE_VS = R"(#version 330
in vec3 vertexPosition; in vec3 vertexNormal; in vec4 vertexColor;
uniform mat4 mvp; uniform mat4 matModel;
out vec3 wp; out vec3 nrm; out vec4 col;
void main(){ wp=(matModel*vec4(vertexPosition,1)).xyz; nrm=mat3(matModel)*vertexNormal; col=vertexColor; gl_Position=mvp*vec4(vertexPosition,1); })";
static const char* SCENE_FS = R"(#version 330
in vec3 wp; in vec3 nrm; in vec4 col; out vec4 o;
uniform vec4 colDiffuse; uniform vec4 wash; uniform vec3 sun; uniform vec3 eye; uniform float receive; uniform sampler2D shadowTex;
uniform vec3 lpos[4]; uniform vec3 lcol[4];
void main(){
  vec4 c=col*colDiffuse; c.rgb=mix(c.rgb,wash.rgb*(0.55+0.45*dot(col.rgb,vec3(0.3,0.6,0.1))),wash.a); float glow=1.0-c.a; vec3 n=normalize(nrm);
  float d=max(dot(n,sun),0.0);
  if(receive>0.5 && n.y>0.5){ vec2 p=wp.xz-sun.xz/sun.y*wp.y; d*=1.0-0.72*texture(shadowTex,p/13.0+0.5).r; }
  vec3 L=mix(vec3(0.30,0.28,0.42),vec3(0.46,0.50,0.62),n.y*0.5+0.5)+vec3(1.0,0.90,0.74)*d*0.78+vec3(0.20,0.19,0.20)*(1.0-receive)*max(dot(n,normalize(vec3(eye.x-wp.x,0.0,eye.z-wp.z))),0.0);
  for(int i=0;i<4;i++){ vec3 v=lpos[i]-wp; float q=dot(v,v); L+=lcol[i]*(0.35+0.65*max(dot(n,normalize(v)),0.0))/(1.0+q*1.6); }
  vec3 r=c.rgb*L;
  r+=pow(1.0-max(dot(n,normalize(eye-wp)),0.0),3.0)*0.16*vec3(0.6,0.7,1.0)*(1.0-receive);
  o=vec4(mix(r,c.rgb*1.15,glow),1.0-glow);
})";
static const char* SHADOW_VS = R"(#version 330
in vec3 vertexPosition; uniform mat4 matModel; uniform vec3 sun;
void main(){ vec3 w=(matModel*vec4(vertexPosition,1)).xyz; vec2 p=w.xz-sun.xz/sun.y*w.y; gl_Position=vec4(p/6.5,0,w.y<-0.3?-2.0:1.0); })";
static const char* SHADOW_FS = "#version 330\nout vec4 o; void main(){o=vec4(1);}";
static const char* POST_FS = R"(#version 330
in vec2 fragTexCoord; out vec4 o;
uniform sampler2D texture0; uniform sampler2D depthTex; uniform vec2 res; uniform float time;
uniform vec2 shockC; uniform float shockR; uniform float shockA; uniform float flash; uniform vec3 flashCol; uniform float vig;
const float N=0.5, F=80.0;
float lin(vec2 u){ float z=texture(depthTex,u).r*2.0-1.0; return 2.0*N*F/(F+N-z*(F-N)); }
float hash(vec2 p){ return fract(sin(dot(p,vec2(127.1,311.7)))*43758.5453); }
void main(){
  vec2 uv=fragTexCoord, px=1.0/res; float asp=res.x/res.y;
  vec2 dv=(uv-shockC)*vec2(asp,1); float dl=length(dv);
  float w=shockA*smoothstep(0.10,0.0,abs(dl-shockR)); vec2 off=dl>0.001?dv/dl*w*0.05/vec2(asp,1):vec2(0);
  uv-=off; vec4 s=texture(texture0,uv); vec3 c=s.rgb; float z=lin(uv);
  if(z>F*0.9){
    vec2 cell=floor(uv*res);
    float t=uv.y; c=mix(vec3(0.16,0.07,0.22),vec3(0.03,0.03,0.10),smoothstep(0.0,0.9,t));
    c+=vec3(0.10,0.05,0.16)*smoothstep(0.35,0.0,abs(t-0.45+0.10*sin(uv.x*5.0+1.0)));
    float h=hash(cell); if(h>0.9965) c+=vec3(0.75,0.8,1.0)*(0.45+0.45*sin(time*2.0+h*9000.0));
  } else {
    float m=min(min(lin(uv+vec2(px.x,0)),lin(uv-vec2(px.x,0))),min(lin(uv+vec2(0,px.y)),lin(uv-vec2(0,px.y))));
    float M=max(max(lin(uv+vec2(px.x,0)),lin(uv-vec2(px.x,0))),max(lin(uv+vec2(0,px.y)),lin(uv-vec2(0,px.y))));
    if(M-z>0.035*z && s.a>0.5){ float l=dot(c,vec3(0.3,0.6,0.1)); c=l<0.26? c*1.5+vec3(0.16,0.11,0.26) : c*0.34; }
  }
  if(w>0.01 && z<F*0.9){ c.r=mix(c.r,texture(texture0,uv+off*0.6).r,0.8); c.b=mix(c.b,texture(texture0,uv-off*0.6).b,0.8); c+=w*0.12; }
  vec3 g=vec3(0); for(int i=0;i<16;i++){ float a=float(i)*2.39996, r=(1.0+float(i)*0.62)*res.y/240.0; vec4 q=texture(texture0,uv+vec2(cos(a),sin(a))*r*px); g+=q.rgb*(1.0-q.a); }
  c+=g/16.0*1.1;
  float y=dot(c,vec3(0.3,0.59,0.11)); c=mix(vec3(y),c,1.14); c=mix(c,smoothstep(0.0,1.0,c),0.35);  // richer colour, more contrast
  c=mix(c,flashCol,flash);
  c*=1.0-vig*dot(fragTexCoord-0.5,fragTexCoord-0.5)*1.3;
  ivec2 ip=ivec2(fragTexCoord*res)&3;
  const float B[16]=float[](0.,8.,2.,10.,12.,4.,14.,6.,3.,11.,1.,9.,15.,7.,13.,5.);
  float lv=32.0; c=floor(clamp(c,0.0,1.0)*lv+0.5+((B[ip.y*4+ip.x]+0.5)/16.0-0.5)*0.6)/lv;
  o=vec4(c,1);
})";
