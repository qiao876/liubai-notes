#version 440
layout(location=0) in vec2 qt_TexCoord0;
layout(location=0) out vec4 fragColor;
layout(std140,binding=0) uniform buf {mat4 qt_Matrix;float qt_Opacity;vec2 size;vec2 offset;vec2 extent;vec2 pointer;vec2 velocity;float radius;float pressed;float strength;};
layout(binding=1) uniform sampler2D source;
float sdf(vec2 p){vec2 q=abs(p-size*.5)-(size*.5-vec2(radius));return length(max(q,0.0))+min(max(q.x,q.y),0.0)-radius;}
void main(){
 vec2 p=qt_TexCoord0*size;float d=sdf(p);float mask=1.0-smoothstep(-.8,.8,d);if(mask<.001){fragColor=vec4(0);return;}
 vec2 normal=normalize(vec2(sdf(p+vec2(.7,0))-sdf(p-vec2(.7,0)),sdf(p+vec2(0,.7))-sdf(p-vec2(0,.7)))+vec2(.00001));
 float edge=exp(-max(-d,0.0)/15.0);float band=sin(clamp(-d/28.0,0.0,1.0)*3.14159265);
 vec2 lens=normal*(band*12.0+edge*3.0)*(1.0+pressed*.3)*strength;
 lens+=velocity*edge*.07;
 vec2 uv=clamp((offset+p+lens)/extent,vec2(.001),vec2(.999));vec3 color=texture(source,uv).rgb;
 float rim=exp(-abs(d+2.0)/2.1);float shade=dot(normal,normalize(vec2(-.6,-.8)));
 float glint=pow(max(0.0,shade),5.0)*rim*.48;
 float pointerLight=exp(-length(p-pointer)/150.0)*edge*.12;
 color=mix(color,vec3(.99,.99,1.0),.035);
 color+=vec3(glint+pointerLight);color-=vec3(max(0.0,-shade)*rim*.16);
 color+=vec3(.035,.035,.035)*edge;
 fragColor=vec4(color*mask,mask)*qt_Opacity;
}
