#include "TURoadSpline.h"

#include "Components/SplineComponent.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInterface.h"

namespace
{
	struct FSection
	{
		TArray<FVector> V;
		TArray<int32> T;
		TArray<FVector> N;
		TArray<FVector2D> UV;
		TArray<FProcMeshTangent> Tan;

		int32 Add(const FVector& P, const FVector& Normal, const FVector2D& Uv, const FVector& Tangent)
		{
			N.Add(Normal);
			UV.Add(Uv);
			Tan.Add(FProcMeshTangent(Tangent, false));
			return V.Add(P);
		}
		// Unreal's face normal convention: (P1 - P2) ^ (P0 - P2)
		void Tri(int32 A, int32 B, int32 C, const FVector& Want)
		{
			const FVector Face = (V[B] - V[C]) ^ (V[A] - V[C]);
			if (FVector::DotProduct(Face, Want) < 0.f) { Swap(B, C); }
			T.Append({ A, B, C });
		}
		void Quad(int32 A, int32 B, int32 C, int32 D, const FVector& Want) // A-B one row, C-D next row
		{
			Tri(A, B, C, Want);
			Tri(B, D, C, Want);
		}
	};
}

ATURoadSpline::ATURoadSpline()
{
	Spline = CreateDefaultSubobject<USplineComponent>(TEXT("Spline"));
	RootComponent = Spline;
	Spline->SetClosedLoop(true);

	RoadMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("RoadMesh"));
	RoadMesh->SetupAttachment(Spline);
	RoadMesh->bUseComplexAsSimpleCollision = true;
	RoadMesh->bUseAsyncCooking = false;
	RoadMesh->SetCollisionProfileName(TEXT("BlockAll"));
}

void ATURoadSpline::ResetSplineFromTrackPoints()
{
	Spline->ClearSplinePoints(false);
	for (const FVector& P : TrackPoints)
	{
		Spline->AddSplinePoint(P, ESplineCoordinateSpace::Local, false);
	}
	Spline->SetClosedLoop(true, false);
	Spline->UpdateSpline();
	RebuildMesh();
}

void ATURoadSpline::SyncSplineIfNeeded()
{
	if (TrackPoints.Num() > 2 && Spline->GetNumberOfSplinePoints() < 3)
	{
		Spline->ClearSplinePoints(false);
		for (const FVector& P : TrackPoints) { Spline->AddSplinePoint(P, ESplineCoordinateSpace::Local, false); }
		Spline->SetClosedLoop(true, false);
		Spline->UpdateSpline();
	}
}

void ATURoadSpline::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	SyncSplineIfNeeded();
	RebuildMesh();
}

float ATURoadSpline::GetTrackLength() const
{
	return Spline->GetSplineLength();
}

float ATURoadSpline::GetDistanceAlongTrack(const FVector& WorldLocation) const
{
	const float Key = Spline->FindInputKeyClosestToWorldLocation(WorldLocation);
	return Spline->GetDistanceAlongSplineAtSplineInputKey(Key);
}

FTransform ATURoadSpline::GetTrackTransformAtDistance(float Distance) const
{
	const float L = GetTrackLength();
	Distance = FMath::Fmod(Distance, L);
	if (Distance < 0.f) { Distance += L; }
	const FVector P = Spline->GetLocationAtDistanceAlongSpline(Distance, ESplineCoordinateSpace::World);
	FVector Dir = Spline->GetDirectionAtDistanceAlongSpline(Distance, ESplineCoordinateSpace::World);
	Dir.Z = 0.f;
	return FTransform(Dir.GetSafeNormal().Rotation(), P);
}

FTransform ATURoadSpline::GetTrackTransformNear(const FVector& WorldLocation) const
{
	return GetTrackTransformAtDistance(GetDistanceAlongTrack(WorldLocation));
}

void ATURoadSpline::RebuildMesh()
{
	RoadMesh->ClearAllMeshSections();
	const float L = Spline->GetSplineLength();
	if (Spline->GetNumberOfSplinePoints() < 3 || L < 1000.f) { return; }

	const int32 N = FMath::Max(8, FMath::CeilToInt(L / SampleStep));
	const float Step = L / N;
	const float HalfW = RoadWidth * 0.5f;
	const FVector Up = FVector::UpVector;

	FSection Road, Kerb, Shoulder, Rail, Start;

	TArray<FVector> Pos, Right, Fwd;
	TArray<float> Dist, Radius;
	for (int32 i = 0; i <= N; ++i)
	{
		const float D = (i == N) ? L : i * Step;
		const float Ds = FMath::Min(D, L - 0.01f);
		FVector P = Spline->GetLocationAtDistanceAlongSpline(Ds, ESplineCoordinateSpace::Local);
		FVector T = Spline->GetDirectionAtDistanceAlongSpline(Ds, ESplineCoordinateSpace::Local);
		FVector Th = FVector(T.X, T.Y, 0.f).GetSafeNormal();
		Pos.Add(P);
		Fwd.Add(T.GetSafeNormal());
		Right.Add((Up ^ Th).GetSafeNormal());
		Dist.Add(D);

		// curvature from heading change over +-2 samples
		auto Heading = [this, L](float X) {
			X = FMath::Fmod(X + L, L);
			const FVector Dir = Spline->GetDirectionAtDistanceAlongSpline(X, ESplineCoordinateSpace::Local);
			return FMath::Atan2(Dir.Y, Dir.X);
		};
		float DA = FMath::FindDeltaAngleRadians(Heading(D - 2.f * Step), Heading(D + 2.f * Step));
		Radius.Add(FMath::Abs(DA) > 1e-4f ? (4.f * Step) / FMath::Abs(DA) : 1e9f);
	}

	// ---- road: asphalt, 3 vertices across so the crown/markings stay crisp
	for (int32 i = 0; i <= N; ++i)
	{
		const FVector Nrm = (Fwd[i] ^ Right[i]).GetSafeNormal();
		const FVector Nn = FVector::DotProduct(Nrm, Up) < 0.f ? -Nrm : Nrm;
		const float V = Dist[i] / 4800.f;    // texture is 13 m wide x 48 m long
		Road.Add(Pos[i] - Right[i] * HalfW, Nn, FVector2D(0.f, V), Fwd[i]);
		Road.Add(Pos[i], Nn, FVector2D(0.5f, V), Fwd[i]);
		Road.Add(Pos[i] + Right[i] * HalfW, Nn, FVector2D(1.f, V), Fwd[i]);
		if (i > 0)
		{
			const int32 a = (i - 1) * 3, b = i * 3;
			Road.Quad(a, a + 1, b, b + 1, Up);
			Road.Quad(a + 1, a + 2, b + 1, b + 2, Up);
		}
	}

	// ---- shoulders (gravel), slightly sloping down to the guardrail
	const float OuterShoulder = HalfW + KerbWidth + ShoulderWidth;
	for (int32 Side = -1; Side <= 1; Side += 2)
	{
		const int32 Base = Shoulder.V.Num();
		for (int32 i = 0; i <= N; ++i)
		{
			const float V = Dist[i] / 600.f;
			Shoulder.Add(Pos[i] + Right[i] * (Side * HalfW) - Up * 1.f, Up, FVector2D(0.f, V), Fwd[i]);
			Shoulder.Add(Pos[i] + Right[i] * (Side * OuterShoulder) - Up * 22.f, Up, FVector2D(ShoulderWidth / 600.f, V), Fwd[i]);
			if (i > 0)
			{
				const int32 a = Base + (i - 1) * 2, b = Base + i * 2;
				Shoulder.Quad(a, a + 1, b, b + 1, Up);
			}
		}
	}

	// ---- kerbs (red/white) where the track turns
	for (int32 Side = -1; Side <= 1; Side += 2)
	{
		for (int32 i = 1; i <= N; ++i)
		{
			const float R = FMath::Min(Radius[i - 1], Radius[i]);
			if (R > KerbMaxRadius) { continue; }
			const int32 Base = Kerb.V.Num();
			for (int32 k = i - 1; k <= i; ++k)
			{
				const float V = Dist[k] / 400.f;
				Kerb.Add(Pos[k] + Right[k] * (Side * HalfW) + Up * 1.f, Up, FVector2D(0.f, V), Fwd[k]);
				Kerb.Add(Pos[k] + Right[k] * (Side * (HalfW + KerbWidth)) + Up * 6.f, Up, FVector2D(1.f, V), Fwd[k]);
			}
			Kerb.Quad(Base, Base + 1, Base + 2, Base + 3, Up);
		}
	}

	// ---- guardrails (box profile: inner face, top, outer face)
	if (bGuardrails)
	{
		const float RailT = 25.f, RailBottom = -65.f;   // reaches into the terrain so no gap shows behind it
		for (int32 Side = -1; Side <= 1; Side += 2)
		{
			const int32 Base = Rail.V.Num();
			for (int32 i = 0; i <= N; ++i)
			{
				const FVector Ground = Pos[i] + Right[i] * (Side * OuterShoulder) - Up * 22.f;
				const FVector Out = Right[i] * (Side * RailT);
				const FVector Inward = -Right[i] * Side;
				const float V = Dist[i] / 400.f;
				Rail.Add(Ground + Up * RailBottom, Inward, FVector2D(0.f, V), Fwd[i]);                 // 0 inner bottom
				Rail.Add(Ground + Up * RailHeight, Inward, FVector2D(0.5f, V), Fwd[i]);                // 1 inner top
				Rail.Add(Ground + Up * RailHeight, Up, FVector2D(0.5f, V), Fwd[i]);                    // 2 top inner
				Rail.Add(Ground + Out + Up * RailHeight, Up, FVector2D(0.6f, V), Fwd[i]);              // 3 top outer
				Rail.Add(Ground + Out + Up * RailHeight, -Inward, FVector2D(0.6f, V), Fwd[i]);         // 4 outer top
				Rail.Add(Ground + Out + Up * RailBottom, -Inward, FVector2D(1.f, V), Fwd[i]);          // 5 outer bottom
				if (i > 0)
				{
					const int32 a = Base + (i - 1) * 6, b = Base + i * 6;
					Rail.Quad(a + 0, a + 1, b + 0, b + 1, Inward);
					Rail.Quad(a + 2, a + 3, b + 2, b + 3, Up);
					Rail.Quad(a + 4, a + 5, b + 4, b + 5, -Inward);
				}
			}
		}
	}

	// ---- start / finish line (chequered), 2 m deep at distance 0
	{
		const FVector P0 = Spline->GetLocationAtDistanceAlongSpline(0.f, ESplineCoordinateSpace::Local);
		const FVector P1 = Spline->GetLocationAtDistanceAlongSpline(200.f, ESplineCoordinateSpace::Local);
		const FVector R0 = Right[0];
		const float Tiles = RoadWidth / 100.f;
		const int32 a = Start.Add(P0 - R0 * HalfW + Up * 2.f, Up, FVector2D(0.f, 0.f), Fwd[0]);
		const int32 b = Start.Add(P0 + R0 * HalfW + Up * 2.f, Up, FVector2D(Tiles, 0.f), Fwd[0]);
		const int32 c = Start.Add(P1 - R0 * HalfW + Up * 2.f, Up, FVector2D(0.f, 2.f), Fwd[0]);
		const int32 d = Start.Add(P1 + R0 * HalfW + Up * 2.f, Up, FVector2D(Tiles, 2.f), Fwd[0]);
		Start.Quad(a, b, c, d, Up);
	}

	auto Emit = [this](int32 Index, FSection& S, UMaterialInterface* M, bool bCollision) {
		if (S.T.Num() == 0) { return; }
		RoadMesh->CreateMeshSection(Index, S.V, S.T, S.N, S.UV, TArray<FColor>(), S.Tan, bCollision);
		if (M) { RoadMesh->SetMaterial(Index, M); }
	};
	Emit(0, Road, RoadMaterial, true);
	Emit(1, Kerb, KerbMaterial, true);
	Emit(2, Shoulder, ShoulderMaterial, true);
	Emit(3, Rail, RailMaterial, true);
	Emit(4, Start, StartLineMaterial, false);
}
