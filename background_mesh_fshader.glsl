#version 330

in vec3 localPos;
in vec3 fragPos;
in vec3 fragNormal;
in vec2 texCoord;
flat in int material;
in float occlusion;
out vec4 fColor;

uniform vec3 floorPattern;
uniform sampler2D floorTexture;
uniform sampler2D curtainTexture;
uniform float floorTextureMean;
uniform float specular;
uniform float shininess;
uniform vec3 lightPos;
uniform vec3 viewPos;
uniform vec3 lightDir;
uniform float spotInner;
uniform float spotOuter;
uniform samplerCube shadowMap;
uniform float farPlane;
uniform float ambientStrength;
uniform float diffuseStrength;

const float shadowBias = 0.03;

const vec3 pcfOffsets[20] = vec3[](
	vec3( 1,  1,  1), vec3( 1, -1,  1), vec3(-1, -1,  1), vec3(-1,  1,  1),
	vec3( 1,  1, -1), vec3( 1, -1, -1), vec3(-1, -1, -1), vec3(-1,  1, -1),
	vec3( 1,  1,  0), vec3( 1, -1,  0), vec3(-1, -1,  0), vec3(-1,  1,  0),
	vec3( 1,  0,  1), vec3(-1,  0,  1), vec3( 1,  0, -1), vec3(-1,  0, -1),
	vec3( 0,  1,  1), vec3( 0, -1,  1), vec3( 0, -1, -1), vec3( 0,  1, -1)
);

float shadowFactor(vec3 pos)
{
	vec3 lightToFrag = pos - lightPos;
	float current = length(lightToFrag);
	float diskRadius = (1.0 + length(viewPos - pos) / farPlane) / 40.0;
	float shadow = 0.0;
	for (int i = 0; i < 20; ++i) {
		float closest = texture(shadowMap, lightToFrag + pcfOffsets[i] * diskRadius).r * farPlane;
		if (current - shadowBias > closest) shadow += 1.0;
	}
	return shadow / 20.0;
}

float spotFactor(vec3 L)
{
	return clamp((dot(-L, normalize(lightDir)) - spotOuter) / (spotInner - spotOuter), 0.0, 1.0);
}

float line(float distance, float width) {
	float aa = max(fwidth(distance), 0.0002);
	return 1.0 - smoothstep(width - aa, width + aa, abs(distance));
}

float circleOutline(float distance, float halfWidth) {
	const float width = 0.015;
	return line(abs(distance)-halfWidth,width);
}

vec3 triangleMosaic(float distance, float along, float cellLength, float halfWidth) {
	float cell = along/cellLength;
	float u = fract(cell);
	float span = mix(1.0-u,u,mod(floor(cell),2.0));
	float triangleDistance = abs(distance)-span*halfWidth;
	float aa = max(fwidth(triangleDistance),0.0002);
	float triangle = 1.0-smoothstep(-aa,aa,triangleDistance+0.006);
	vec3 mosaic = mix(vec3(0.38,0.23,0.12),vec3(0.92,0.89,0.79),triangle);
	float jointDistance = min(u,1.0-u)*cellLength;
	return mix(mosaic,vec3(0.67,0.48,0.23),line(jointDistance,0.009));
}

const float designHalfSize = 9.19238816;
const float borderReferenceSize = 5.4;
const vec3 marbleWhite = vec3(0.96,0.95,0.90);
const vec3 purbeck = vec3(0.33,0.31,0.27);
const vec3 porphyry = vec3(0.55,0.17,0.15);
const vec3 serpentine = vec3(0.24,0.38,0.23);
const vec3 tesseraGold = vec3(0.67,0.48,0.23);
const vec3 tesseraDark = vec3(0.12,0.13,0.11);

float inside(float x, float lo, float hi)
{
	float aa = max(fwidth(x), 0.0002);
	return smoothstep(lo-aa,lo+aa,x)*(1.0-smoothstep(hi-aa,hi+aa,x));
}

float disc(float r, float radius)
{
	float aa = max(fwidth(r), 0.0002);
	return 1.0-smoothstep(radius-aa,radius+aa,r);
}

vec3 roundel(vec2 c, float radius, vec3 core)
{
	float r = length(c);
	float ringWidth = radius*0.22;
	float coreRadius = radius-ringWidth;
	float angle = atan(c.y,c.x)+3.14159265359;
	float circumference = 6.28318530718*(coreRadius+ringWidth*0.5);
	float cells = max(2.0,2.0*floor(circumference/(2.6*ringWidth)+0.5));
	vec3 color = triangleMosaic(r-coreRadius-ringWidth*0.5,angle*(coreRadius+ringWidth*0.5),
								circumference/cells,ringWidth*0.5);
	color = mix(color,marbleWhite,disc(r,coreRadius));
	color = mix(color,core,disc(r,coreRadius-ringWidth*0.35));
	color = mix(color,tesseraDark,max(line(r-radius,0.008),line(r-coreRadius,0.006)));
	return color;
}

vec3 guillocheBand(float along, float across, float width)
{
	float spacing = width;
	float index = floor(along/spacing+0.5);
	vec2 c = vec2(along-index*spacing,across);
	float radius = width*0.43;
	vec3 core = mix(porphyry,serpentine,step(0.5,mod(index,2.0)));
	vec3 color = triangleMosaic(across,along,width*0.16,width*0.5);
	color = mix(color,marbleWhite,line(abs(across)-width*0.5,width*0.04));
	float knot = line(length(vec2(abs(c.x)-spacing*0.5,across))-width*0.1,width*0.035);
	color = mix(color,marbleWhite,knot);
	return mix(color,roundel(c,radius,core),disc(length(c),radius));
}

vec3 panelBand(float along, float across, float width)
{
	float panelLength = width*1.5;
	float index = floor(along/panelLength+0.5);
	vec2 c = vec2(along-index*panelLength,across);
	vec2 extent = vec2(panelLength,width)*0.5;
	vec2 g = vec2(c.x+c.y,c.x-c.y)/(width*0.2);
	vec2 f = fract(g);
	float checker = mod(floor(g.x)+floor(g.y),2.0);
	vec3 lattice = mix(porphyry,marbleWhite,checker);
	lattice = mix(lattice,tesseraDark,max(line(min(f.x,1.0-f.x)*width*0.2,0.006),line(min(f.y,1.0-f.y)*width*0.2,0.006)));
	float lozenge = abs(c.x)/(extent.x*0.9)+abs(c.y)/(extent.y*0.9);
	vec3 medallion = triangleMosaic(c.y,c.x,width*0.14,extent.y);
	medallion = mix(medallion,serpentine,1.0-smoothstep(0.98,1.0,lozenge));
	medallion = mix(medallion,marbleWhite,line(lozenge-1.0,0.05));
	medallion = mix(medallion,roundel(c,extent.y*0.55,porphyry),disc(length(c),extent.y*0.55));
	vec3 color = mod(index,2.0) < 0.5 ? lattice : medallion;
	float frame = max(1.0-inside(abs(c.x),-1.0,extent.x-width*0.06),1.0-inside(abs(c.y),-1.0,extent.y-width*0.06));
	return mix(color,marbleWhite,frame);
}

vec3 cosmatiBorder(vec2 q, float halfSize)
{
	float scale = halfSize/borderReferenceSize;
	float strip = 0.08*scale;
	float guillocheWidth = 0.78*scale;
	float panelWidth = 1.36*scale;
	float ringWidth = 3.0*strip+guillocheWidth+panelWidth;
	float dx = abs(q.x)-halfSize;
	float dy = abs(q.y)-halfSize;
	float d = max(dx,dy);
	float along = dx > dy ? q.y : q.x;
	float ring = clamp(floor(d/ringWidth),0.0,1.0);
	float r = d-ring*ringWidth;
	float g0 = strip;
	float g1 = g0+guillocheWidth;
	float p0 = g1+strip;
	float p1 = p0+panelWidth;
	float outer = 2.0*ringWidth;
	float panelAlong = along+ring*panelWidth*0.75;

	vec2 slab = vec2(q.x/1.8,q.y/0.9+0.5*floor(q.x/1.8));
	vec2 joints = abs(fract(slab)-0.5)*vec2(1.8,0.9);
	vec3 color = mix(purbeck,purbeck*0.55,max(line(0.9-joints.x*2.0,0.012),line(0.45-joints.y,0.006)));
	color = mix(color,marbleWhite,inside(d,outer,outer+strip));
	vec3 bands = purbeck*0.8;
	bands = mix(bands,guillocheBand(along,r-(g0+g1)*0.5,guillocheWidth),inside(r,g0,g1));
	bands = mix(bands,marbleWhite,inside(r,g1,p0));
	bands = mix(bands,panelBand(panelAlong,r-(p0+p1)*0.5,panelWidth),inside(r,p0,p1));
	color = mix(color,bands,inside(d,0.0,outer));

	vec2 cornerPoint = vec2(dx,dy)-vec2(outer*0.5);
	float cornerArea = inside(dx,0.0,outer)*inside(dy,0.0,outer);
	vec3 corner = mix(serpentine,marbleWhite,1.0-inside(max(abs(cornerPoint.x),abs(cornerPoint.y)),-1.0,outer*0.5-strip));
	corner = mix(corner,roundel(cornerPoint,outer*0.42,porphyry),disc(length(cornerPoint),outer*0.42));
	return mix(color,corner,cornerArea);
}

void main()
{
	vec3 color;
	if (material == 1) {
		float damask = texture(curtainTexture,texCoord).r;
		color = mix(vec3(0.51,0.70,0.40),vec3(0.56,0.735,0.44),damask);
	} else if (material == 2) {
		const float outerWidth = 0.48;
		const float diamondHalfWidth = 0.33;
		const float patternHalfWidth = 0.11;
		vec2 q = localPos.xz - floorPattern.xy;
		float halfSize = designHalfSize;
		vec2 p = q * (designHalfSize / floorPattern.z);
		float edgeDistance = halfSize - max(abs(p.x),abs(p.y));
		float aa = max(fwidth(edgeDistance),0.0002);
		color = vec3(0.86,0.66,0.65);
		float outerFrame = 1.0 - smoothstep(outerWidth-aa,outerWidth+aa,edgeDistance);
		vec2 rotated = vec2(p.x+p.y,p.y-p.x)*0.70710678;
		float diamondHalfSize = (halfSize-outerWidth)*0.70710678-diamondHalfWidth;
		float diamondDistance = max(abs(rotated.x),abs(rotated.y))-diamondHalfSize;
		float circleGap = 2.0*diamondHalfWidth;
		float circleRadius = (diamondHalfSize-2.0*diamondHalfWidth-circleGap)*0.95;
		float radius = length(p);
		float circleDistance = radius-circleRadius;
		float diamondAA = max(fwidth(diamondDistance),0.0002);
		float circleAA = max(fwidth(circleDistance),0.0002);
		float insideDiamond = 1.0-smoothstep(-diamondAA,diamondAA,diamondDistance);
		float outsideCircle = smoothstep(-circleAA,circleAA,circleDistance);
		color = mix(color,vec3(0.24,0.38,0.23),insideDiamond*outsideCircle);
		float innerFrame = line(diamondDistance,diamondHalfWidth);
		color = mix(color,vec3(0.96,0.95,0.90),max(outerFrame,innerFrame));
		float along;
		if (abs(rotated.x) > abs(rotated.y))
			along = rotated.x > 0.0 ? rotated.y+diamondHalfSize : 5.0*diamondHalfSize-rotated.y;
		else
			along = rotated.y > 0.0 ? 3.0*diamondHalfSize-rotated.x : 7.0*diamondHalfSize+rotated.x;
		float cellsPerSide = max(2.0,2.0*floor(diamondHalfSize/(2.0*patternHalfWidth)+0.5));
		float cellLength = 2.0*diamondHalfSize/cellsPerSide;
		vec3 mosaic = triangleMosaic(diamondDistance,along,cellLength,patternHalfWidth);
		color = mix(color,mosaic,line(diamondDistance,patternHalfWidth));
		float circumference = 6.28318530718*circleRadius;
		float circleCells = max(2.0,2.0*floor(circumference/(2.0*cellLength)+0.5));
		float angle = radius > 0.0001 ? atan(p.y,p.x)+3.14159265359 : 0.0;
		vec3 circleMosaic = triangleMosaic(circleDistance,angle*circleRadius,
										   circumference/circleCells,patternHalfWidth);
		color = mix(color,vec3(0.96,0.95,0.90),line(circleDistance,diamondHalfWidth));
		color = mix(color,circleMosaic,line(circleDistance,patternHalfWidth));
		float checkerRadius = circleRadius-2.0*diamondHalfWidth;
		float checkerCells = max(2.0,2.0*floor(6.28318530718*checkerRadius/(2.0*diamondHalfWidth)+0.5));
		vec2 checkerUV = vec2(angle*checkerCells/6.28318530718,
							  (radius-checkerRadius+diamondHalfWidth)/diamondHalfWidth);
		vec2 waves = sin(3.14159265359*checkerUV);
		vec2 checkerAA = max(fwidth(waves),vec2(0.0002));
		vec2 cells = smoothstep(-checkerAA,checkerAA,waves);
		float checker = cells.x+cells.y-2.0*cells.x*cells.y;
		vec3 checkerColor = mix(vec3(0.96,0.95,0.90),vec3(0.12,0.13,0.11),checker);
		color = mix(color,checkerColor,line(radius-checkerRadius,diamondHalfWidth));
		float centerOutlines = max(circleOutline(circleDistance,diamondHalfWidth),
								   circleOutline(radius-checkerRadius,diamondHalfWidth));
		color = mix(color,vec3(0.0),centerOutlines);
		float checkerOuterRadius = checkerRadius+diamondHalfWidth;
		float smallOuterRadius = (diamondHalfSize-diamondHalfWidth-
								  checkerOuterRadius*0.70710678)/(1.0+0.70710678);
		float smallRadius = smallOuterRadius-diamondHalfWidth;
		float smallOffset = checkerOuterRadius+smallOuterRadius;
		vec2 smallCenter = abs(p.x) > abs(p.y)
			? vec2(p.x >= 0.0 ? smallOffset : -smallOffset,0.0)
			: vec2(0.0,p.y >= 0.0 ? smallOffset : -smallOffset);
		vec2 smallPoint = p-smallCenter;
		float smallRadial = length(smallPoint);
		float smallDistance = smallRadial-smallRadius;
		float smallAA = max(fwidth(smallDistance),0.0002);
		float smallFill = 1.0-smoothstep(-smallAA,smallAA,smallDistance);
		color = mix(color,vec3(0.86,0.66,0.65),smallFill);
		color = mix(color,vec3(0.96,0.95,0.90),line(smallDistance,diamondHalfWidth));
		float smallCircumference = 6.28318530718*smallRadius;
		float smallCells = max(2.0,2.0*floor(smallCircumference/(2.0*cellLength)+0.5));
		float smallAngle = smallRadial > 0.0001 ? atan(smallPoint.y,smallPoint.x)+3.14159265359 : 0.0;
		vec3 smallMosaic = triangleMosaic(smallDistance,smallAngle*smallRadius,
										  smallCircumference/smallCells,patternHalfWidth);
		color = mix(color,smallMosaic,line(smallDistance,patternHalfWidth));
		color = mix(color,vec3(0.0),circleOutline(smallDistance,diamondHalfWidth));
		float squareInnerHalfSize = halfSize-outerWidth;
		float cornerOuterRadius = (squareInnerHalfSize-
			(diamondHalfSize-diamondHalfWidth)*0.70710678)/(1.0+0.70710678);
		float cornerHalfWidth = 2.0*diamondHalfWidth;
		float cornerPatternHalfWidth = 2.0*patternHalfWidth;
		float cornerRadius = cornerOuterRadius-cornerHalfWidth;
		float cornerOffset = squareInnerHalfSize-cornerOuterRadius;
		vec2 cornerCenter = vec2(p.x >= 0.0 ? cornerOffset : -cornerOffset,
								 p.y >= 0.0 ? cornerOffset : -cornerOffset);
		vec2 cornerPoint = p-cornerCenter;
		float cornerRadial = length(cornerPoint);
		float cornerDistance = cornerRadial-cornerRadius;
		float cornerAA = max(fwidth(cornerDistance),0.0002);
		float cornerInnerDistance = cornerDistance+cornerHalfWidth;
		float cornerFill = 1.0-smoothstep(-cornerAA,cornerAA,cornerInnerDistance);
		float cornerCoverage = 1.0-smoothstep(-cornerAA,cornerAA,cornerRadial-cornerOuterRadius);
		color = mix(color,vec3(0.96,0.95,0.90),cornerCoverage);
		float cornerCircumference = 6.28318530718*cornerRadius;
		float cornerCellLength = 2.0*cellLength;
		float cornerCells = max(2.0,2.0*floor(cornerCircumference/(2.0*cornerCellLength)+0.5));
		float cornerAngle = cornerRadial > 0.0001 ? atan(cornerPoint.y,cornerPoint.x)+3.14159265359 : 0.0;
		vec3 cornerMosaic = triangleMosaic(cornerDistance,cornerAngle*cornerRadius,
										   cornerCircumference/cornerCells,cornerPatternHalfWidth);
		color = mix(color,cornerMosaic,line(cornerDistance,cornerPatternHalfWidth));
		color = mix(color,vec3(0.96,0.95,0.90),cornerFill);
		color = mix(color,vec3(0.0),circleOutline(cornerDistance,cornerHalfWidth));
		float patternEdge = floorPattern.z - max(abs(q.x),abs(q.y));
		float patternAA = max(fwidth(patternEdge),0.0002);
		color = mix(cosmatiBorder(q,floorPattern.z),color,smoothstep(-patternAA,patternAA,patternEdge));
		float mottling = texture(floorTexture,texCoord).r-floorTextureMean;
		color *= clamp(1.0+2.4*mottling,0.78,1.18);
	} else color = vec3(0.30,0.28,0.23);

	vec3 N = normalize(fragNormal);
	if (!gl_FrontFacing) N = -N;
	vec3 L = normalize(lightPos - fragPos);
	vec3 V = normalize(viewPos - fragPos);
	vec3 H = normalize(L + V);
	float Kd = max(dot(N, L), 0.0);
	float nDotV = max(dot(N, V), 0.0);
	float nDotH = max(dot(N, H), 0.0);
	float lit = (1.0 - shadowFactor(fragPos)) * spotFactor(L);

	vec3 result = color * (ambientStrength + lit * diffuseStrength * Kd);
	if (material == 1) {
		vec3 sheenTint = mix(color, vec3(0.92, 0.94, 0.85), 0.35);
		float sheen = 0.10 * pow(nDotH, 8.0) + 0.05 * pow(1.0 - nDotV, 3.0);
		result = (result + sheenTint * sheen * lit * Kd) * occlusion;
	} else if (material == 2) {
		float reflection = specular * (pow(nDotH, max(shininess, 1.0)) + 0.1 * pow(nDotH, 20.0));
		result += vec3(1.0, 0.98, 0.94) * reflection * lit * Kd * step(0.0001, nDotV);
	}
	fColor = vec4(result, 1.0);
}
