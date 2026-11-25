#version 330
layout(location=0) in vec3 a_Position;
layout(location=1) in vec3 a_Normal;
layout(location=2) in vec2 a_Uv;
layout(location=3) in vec4 a_Joints;
layout(location=4) in vec4 a_Weights;
uniform mat4 u_Bones[64];
uniform mat4 u_Node;
uniform bool u_Skinned;
uniform vec4 u_Instance;
uniform float u_Height;
uniform float u_Yaw;
uniform vec2 u_Camera;
uniform vec2 u_Viewport;
out vec3 v_Normal;
out vec2 v_Uv;
out vec3 v_World;
void main()
{
    mat4 transform = u_Node;
    if (u_Skinned)
    {
        transform = u_Bones[int(a_Joints.x)] * a_Weights.x
                  + u_Bones[int(a_Joints.y)] * a_Weights.y
                  + u_Bones[int(a_Joints.z)] * a_Weights.z
                  + u_Bones[int(a_Joints.w)] * a_Weights.w;
    }
    vec3 local = (transform * vec4(a_Position, 1.0)).xyz * u_Instance.w;
    float c = cos(u_Yaw), s = sin(u_Yaw);
    mat3 rotation = mat3(c,0,-s, 0,1,0, s,0,c);
    vec3 world = rotation * local + vec3(u_Instance.x,u_Height,u_Instance.z);
    vec2 ground = world.xz - u_Camera;
    vec2 screen = vec2((ground.x-ground.y)*30.0, -(ground.x+ground.y)*15.0 + world.y*40.0-15.0);
    gl_Position = vec4(screen*2.0/u_Viewport, -(ground.x+ground.y)*0.002-world.y*0.001, 1.0);
    v_Normal = normalize(rotation * mat3(transform) * a_Normal);
    v_Uv = a_Uv;
    v_World = world;
}
