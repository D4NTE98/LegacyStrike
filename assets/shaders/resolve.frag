#version 120
uniform sampler2D scene;
uniform sampler2D sceneDepth;
uniform vec2 pixel;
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
    c=mix(c,horizontal>vertical?(e+w)*0.5:(n+south)*0.5,edge);
    float d=linearDepth(uv);
    float occlusion=0.0;
    float samples=0.0;
    vec3 bloom=bright(uv)*0.20;
    for(int i=0;i<8;++i){
        float angle=float(i)*0.78539816;
        vec2 dir=vec2(cos(angle),sin(angle));
        for(int ring=1;ring<=3;++ring) {
            float radius=clamp(0.20/(max(d,0.2)*pixel.y),2.0,32.0)*float(ring)/3.0;
            vec2 offset=dir*pixel*radius;
            float neighbor=linearDepth(clamp(uv+offset,pixel,1.0-pixel));
            float delta=d-neighbor;
            float weight=1.0/(1.0+float(ring)*0.35);
            occlusion+=smoothstep(0.035,0.16,delta)*(1.0-smoothstep(0.25,0.85,delta))*weight;
            samples+=weight;
        }
        bloom+=bright(clamp(uv+dir*pixel*5.0,pixel,1.0-pixel))*0.065;
        bloom+=bright(clamp(uv+dir*pixel*11.0,pixel,1.0-pixel))*0.035;
    }
    if(d<319.0) c*=1.0-0.48*clamp(occlusion/max(samples,0.001),0.0,1.0);
    c+=bloom*0.22;
    c*=1.06;
    c=clamp((c*(2.51*c+0.03))/(c*(2.43*c+0.59)+0.14),0.0,1.0);
    c=pow(c,vec3(1.0/2.2));
    float luminance=dot(c,weights);
    c=mix(vec3(luminance),c,1.06);
    vec2 centered=uv*2.0-1.0;
    c*=1.0-0.10*smoothstep(0.45,1.7,dot(centered,centered));
    gl_FragColor=vec4(clamp(c,0.0,1.0),1.0);
}
