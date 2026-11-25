#version 330
uniform vec4 u_Color;
uniform vec4 u_Tint;
uniform bool u_OverrideColor;
uniform float u_Flash;
uniform bool u_Textured;
uniform sampler2D u_Texture;
uniform bool u_HasNormal;
uniform sampler2D u_NormalTexture;
uniform bool u_HasRoughness;
uniform sampler2D u_RoughnessTexture;
uniform float u_Roughness;
in vec3 v_Normal;
in vec2 v_Uv;
in vec3 v_World;
out vec4 color;
void main()
{
    vec4 base = u_Color * u_Tint;
    if (u_OverrideColor) base = u_Tint;
    if (u_Textured) base *= texture(u_Texture, v_Uv);
    if (base.a < 0.2) discard;
    vec3 normal = normalize(v_Normal);
    if (u_HasNormal)
    {
        vec3 dx = dFdx(v_World), dy = dFdy(v_World);
        vec2 uvx = dFdx(v_Uv), uvy = dFdy(v_Uv);
        vec3 tangent = dx * uvy.y - dy * uvx.y;
        if (dot(tangent,tangent)>0.000001)
        {
            tangent = normalize(tangent-normal*dot(normal,tangent));
            float handedness = uvx.x*uvy.y-uvx.y*uvy.x < 0.0 ? -1.0 : 1.0;
            vec3 bitangent = cross(normal,tangent)*handedness;
            normal = normalize(mat3(tangent,bitangent,normal)*(texture(u_NormalTexture,v_Uv).xyz*2.0-1.0));
        }
    }
    vec3 light = normalize(vec3(-0.5,1.0,0.4));
    float diffuse = max(dot(normal,light),0.0);
    float roughness = u_Roughness;
    if (u_HasRoughness) roughness *= texture(u_RoughnessTexture,v_Uv).g;
    vec3 lit = base.rgb * (0.42 + diffuse*0.65);
    vec3 halfway = normalize(light+normalize(vec3(1.0,1.6,1.0)));
    lit += vec3(0.08)*pow(max(dot(normal,halfway),0.0),mix(64.0,4.0,roughness))*(1.0-roughness);
    color = vec4(mix(lit,vec3(1.0,0.6,0.4),u_Flash),base.a);
}
