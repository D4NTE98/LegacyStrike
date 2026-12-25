#version 120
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
