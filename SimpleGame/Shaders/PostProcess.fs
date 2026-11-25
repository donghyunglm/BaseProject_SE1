#version 330

in vec2 v_TexCoord;
layout(location=0) out vec4 FragColor;

uniform sampler2D u_Scene;
uniform float u_Time;
uniform vec2 u_Resolution;

float randomNoise(vec2 position)
{
	return fract(sin(dot(position, vec2(12.9898, 78.233)) + u_Time) * 43758.5453);
}

void main()
{
	vec2 centered = v_TexCoord - vec2(0.5);
	float edge = smoothstep(0.30, 0.76, length(centered * vec2(1.0, 0.86)));
	vec2 aberration = centered * 0.00015;
	float red = texture(u_Scene, v_TexCoord + aberration).r;
	float green = texture(u_Scene, v_TexCoord).g;
	float blue = texture(u_Scene, v_TexCoord - aberration).b;
	vec3 color = vec3(red, green, blue);
	color = pow(color, vec3(0.99));
	color *= vec3(1.015, 1.01, 0.995);
	float grain = (randomNoise(gl_FragCoord.xy / max(u_Resolution, vec2(1.0))) - 0.5) * 0.002;
	color += grain;
	color *= 1.0 - edge * 0.07;
	FragColor = vec4(color, 1.0);
}
