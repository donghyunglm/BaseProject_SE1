#version 330
in vec2 v_TexCoord;
out vec4 FragColor;
uniform sampler2D u_Grass;
uniform vec2 u_Camera;
uniform vec2 u_Resolution;
uniform vec2 u_Trail[5];
uniform vec2 u_Towns[5];
uniform float u_TownLit[5];
uniform float u_Time;
float hash(vec2 p)
{
	return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);
}
float segmentDistance(vec2 p, vec2 a, vec2 b)
{
	vec2 ab = b - a;
	return length(p - a - ab * clamp(dot(p - a, ab) / dot(ab, ab), 0.0, 1.0));
}
void main()
{
	vec2 pixel = (v_TexCoord - 0.5) * u_Resolution;
	vec2 world = vec2(pixel.x / 60.0 - (pixel.y + 15.0) / 30.0,
	                  -pixel.x / 60.0 - (pixel.y + 15.0) / 30.0) + u_Camera;
	// Asymmetric frontier progression routes (non-pentagon branching roads)
	float pathDistance = 1000.0;
	pathDistance = min(pathDistance, segmentDistance(world, u_Towns[0], u_Towns[1]));
	pathDistance = min(pathDistance, segmentDistance(world, u_Towns[1], u_Towns[2]));
	pathDistance = min(pathDistance, segmentDistance(world, u_Towns[1], u_Towns[3]));
	pathDistance = min(pathDistance, segmentDistance(world, u_Towns[3], u_Towns[4]));
	pathDistance = min(pathDistance, segmentDistance(world, u_Towns[2], u_Towns[4]));
	// The lake path joins the first village square to the fixed lakeside shrine.
	pathDistance = min(pathDistance, segmentDistance(world, u_Towns[0], u_Towns[0] + vec2(20.0, -11.2)));
	float villageDistance = 1000.0;
	float warmSettlement = 0.0;
	float darkOutpost = 0.0;
	for (int i = 0; i < 5; ++i)
	{
		float d = length(world - u_Towns[i]);
		villageDistance = min(villageDistance, d);
		float falloff = 1.0 - smoothstep(2.0, 17.5, d);
		warmSettlement = max(warmSettlement, falloff * u_TownLit[i]);
		darkOutpost = max(darkOutpost, falloff * (1.0 - u_TownLit[i]));
	}
	float service = 1000.0;
	for(int i=1;i<5;++i) service=min(service,segmentDistance(world,u_Trail[i-1],u_Trail[i]));
	float noise = hash(floor(world * 3.0));
	float road = 1.0 - smoothstep(1.65, 2.5, pathDistance + (noise - 0.5) * 0.24);
	float square = 1.0 - smoothstep(6.0, 9.0, villageDistance);
	vec3 grassSample = texture(u_Grass, fract(world / 10.0)).rgb;
	float grassLuma = dot(grassSample, vec3(0.299, 0.587, 0.114));
	vec3 darkAshGround = mix(vec3(0.06, 0.09, 0.12), vec3(0.14, 0.21, 0.22), clamp(grassLuma * 1.15, 0.0, 1.0));
	vec3 mossTint = grassSample * vec3(0.24, 0.34, 0.36);
	vec3 ground = mix(darkAshGround, mossTint, 0.42);
	float grain = hash(floor(world * 22.0));
	vec3 roadTone = mix(vec3(0.15, 0.17, 0.19), vec3(0.23, 0.24, 0.25), grain * 0.6);
	vec2 stone = fract(vec2(world.x + floor(world.y * 1.3) * 0.35, world.y) * 1.3);
	float mortar = smoothstep(0.02, 0.075, min(min(stone.x, stone.y), min(1.0 - stone.x, 1.0 - stone.y)));
	vec3 cobble = mix(vec3(0.14, 0.16, 0.18), vec3(0.25, 0.26, 0.25), mortar);
	vec3 color = mix(ground, roadTone, road * 0.88);
	vec3 serviceTone = vec3(0.12, 0.24, 0.28) + grain * 0.06;
	color = mix(color, serviceTone, (1.0 - smoothstep(1.3, 2.2, service)) * 0.88);
	color = mix(color, cobble, square * 0.78);
	// Lit reclaimed settlements glow warmly; unreclaimed ruins carry a faint crimson threat tint.
	color += vec3(0.22, 0.13, 0.048) * warmSettlement * warmSettlement;
	color += vec3(0.11, 0.02, 0.025) * darkOutpost * darkOutpost;
	float mist = sin(world.x * 0.11 + u_Time * 0.06) * sin(world.y * 0.08 - u_Time * 0.04);
	color *= 0.94 + mist * 0.06;
	color += vec3(0.015, 0.035, 0.05) * (1.0 - warmSettlement) * (0.5 + 0.5 * mist);
	FragColor = vec4(color, 1.0);
}
