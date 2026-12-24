#version 440
// Copyright (c) 2021 Advanced Micro Devices, Inc. All rights reserved.
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:
// The above copyright notice and this permission notice shall be included in
// all copies or substantial portions of the Software.
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
// THE SOFTWARE.
layout(location=0) in vec2 vUv;
layout(location=0) out vec4 outColor;
layout(std140,binding=0) uniform param { mat4 qt_Matrix; float qt_Opacity; float fuerza; };
layout(binding=1) uniform sampler2D tDiffuse;
vec3 leer(ivec2 p){return texelFetch(tDiffuse,clamp(p,ivec2(0),textureSize(tDiffuse,0)-1),0).rgb;}

    const ivec2 off[12]=ivec2[12](ivec2(0,-1),ivec2(1,-1),ivec2(-1,0),ivec2(0),ivec2(1,0),ivec2(2,0),
      ivec2(-1,1),ivec2(0,1),ivec2(1,1),ivec2(2,1),ivec2(0,2),ivec2(1,2));
    void main(){
      vec2 p=vUv*vec2(textureSize(tDiffuse,0))-.5, f=fract(p);
      vec3 c[12]; float l[12];
      for(int i=0;i<12;i++){ c[i]=leer(ivec2(floor(p))+off[i]); l[i]=dot(c[i],vec3(.5,1.,.5)); }
      vec2 dir=vec2(0.); float len=0.;
      for(int i=0;i<4;i++){
        int j=3+i%2+4*(i/2);
        vec2 a=vec2(l[j-1],l[i<2?i:j-4]), b=vec2(l[j+1],l[i<2?j+4:i+8]);
        float w=(i%2==0?1.-f.x:f.x)*(i<2?1.-f.y:f.y);
        dir+=(b-a)*w;
        vec2 r=min(vec2(1.),abs(b-a)/max(vec2(1e-6),max(abs(b-l[j]),abs(l[j]-a))));
        len+=dot(r,r)*w;
      }
      dir=dot(dir,dir)<1./32768.?vec2(1.,0.):normalize(dir);
      len*=len*.25;
      vec2 scale=mix(vec2(1.),vec2(1./max(abs(dir.x),abs(dir.y)),.5),len);
      float lob=.5-.29*len, total=0.; vec3 sum=vec3(0.);
      for(int i=0;i<12;i++){
        vec2 d=vec2(off[i])-f;
        vec2 v=vec2(dot(d,dir),dot(d,vec2(-dir.y,dir.x)))*scale;
        float r=min(dot(v,v),1./lob), b=.4*r-1., a=lob*r-1.;
        float w=(1.5625*b*b-.5625)*a*a;
        sum+=w*c[i]; total+=w;
      }
      vec3 lo=min(min(c[3],c[4]),min(c[7],c[8])), hi=max(max(c[3],c[4]),max(c[7],c[8]));
      outColor=vec4(clamp(sum/max(total,1e-6),lo,hi),1.);
    }
