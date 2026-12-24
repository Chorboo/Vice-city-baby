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

    void main(){
      ivec2 p=ivec2(vUv*vec2(textureSize(tDiffuse,0))),x=ivec2(1,0),y=ivec2(0,1);
      vec3 a=leer(p-x),b=leer(p+x),c=leer(p-y),d=leer(p+y),e=leer(p);
      vec3 lo=min(min(a,b),min(c,d)),hi=max(max(a,b),max(c,d));
      vec3 l=max(-min(lo,e)/max(4.*hi,vec3(1e-6)),(1.-max(hi,e))/min(4.*lo-4.,vec3(-1e-6)));
      float w=clamp(max(l.x,max(l.y,l.z)),-.1875,0.)*fuerza;
      outColor=vec4((e+w*(a+b+c+d))/(1.+4.*w),1.);
    }
