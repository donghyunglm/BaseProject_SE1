#version 330

in vec2 v_TexCoord;
layout(location=0) out vec4 FragColor;

uniform float u_Time;
uniform int u_EffectType;
uniform float u_State;

float hash(vec2 position)
{
	return fract(sin(dot(position, vec2(127.1, 311.7))) * 43758.5453);
}

void main()
{
	vec2 uv = v_TexCoord;

	if (u_EffectType == 0)
	{
		float sway = sin(uv.y * 11.0 + u_Time * 5.0) * 0.08;
		sway += sin(uv.y * 23.0 - u_Time * 8.0) * 0.035;
		float flameWidth = mix(0.46, 0.03, uv.y);
		float shape = 1.0 - smoothstep(flameWidth - 0.08, flameWidth, abs(uv.x - 0.5 + sway));
		float breakup = 0.78 + hash(floor(uv * vec2(8.0, 15.0) + u_Time * 4.0)) * 0.22;
		float alpha = shape * smoothstep(0.0, 0.12, uv.y) * smoothstep(1.0, 0.55, uv.y) * breakup;
		vec3 fireColor = mix(vec3(1.0, 0.12, 0.02), vec3(1.0, 0.92, 0.30), uv.y);
		FragColor = vec4(fireColor, alpha);
	}
	else
	{
		vec2 centered = uv - vec2(0.5);
		float lakeMask = 1.0 - smoothstep(0.42, 0.50, length(centered * vec2(1.0, 1.55)));
		float waveA = sin(uv.x * 35.0 + uv.y * 15.0 + u_Time * 2.4);
		float waveB = sin(uv.x * 19.0 - uv.y * 27.0 - u_Time * 1.7);
		float crest = smoothstep(0.72, 1.0, waveA * 0.62 + waveB * 0.38);
		vec3 polluted = vec3(0.28, 0.31, 0.44);
		vec3 restored = vec3(0.12, 0.65, 0.76);
		vec3 color = mix(polluted, restored, u_State);
		color += crest * mix(vec3(0.18, 0.16, 0.26), vec3(0.30, 0.35, 0.30), u_State);
		FragColor = vec4(color, lakeMask * 0.92);
	}
}
