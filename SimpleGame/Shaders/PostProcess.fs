#version 330

in vec2 v_TexCoord;
layout(location=0) out vec4 FragColor;

uniform sampler2D u_Scene;
uniform float u_Time;
uniform vec2 u_Resolution;
uniform float u_DamageFlash;

float randomNoise(vec2 position)
{
	return fract(sin(dot(position, vec2(12.9898, 78.233)) + u_Time) * 43758.5453);
}

void main()
{
	vec2 centered = v_TexCoord - vec2(0.5);
	float radial = length(centered * vec2(1.05, 0.92));
	float edge = smoothstep(0.28, 0.80, radial);
	float flash = clamp(u_DamageFlash, 0.0, 1.0);
	vec2 aberration = centered * (0.00025 + flash * 0.0045);
	float red = texture(u_Scene, v_TexCoord + aberration).r;
	float green = texture(u_Scene, v_TexCoord).g;
	float blue = texture(u_Scene, v_TexCoord - aberration).b;
	vec3 color = vec3(red, green, blue);
	// Postwar SF cinematic contrast: deeper shadows, cool slate lowlights, preserved bright glows.
	color = pow(max(color, vec3(0.0)), vec3(1.06));
	color *= vec3(0.96, 0.99, 1.03);
	float grain = (randomNoise(gl_FragCoord.xy / max(u_Resolution, vec2(1.0))) - 0.5) * 0.006;
	color += grain;
	color *= 1.0 - edge * 0.28;
	// Red danger vignette when player takes damage.
	float hitEdge = smoothstep(0.18, 0.72, radial) * flash;
	color = mix(color, vec3(0.92, 0.14, 0.10), hitEdge * 0.62);
	FragColor = vec4(clamp(color, 0.0, 1.0), 1.0);
}
