#include "RidgePart.h"

// The products each kind of part comes in (modular parts M1). Every name and maker is fictional. A product's specs
// are the part's own settings, by name, written as the Details panel would take them (so a cassette's cogs are
// "(11,12,13,15,17,21,25)"). The first product of each kind is what the bike starts with.

namespace RidgePartCatalogue
{
	struct FProduct
	{
		ERidgePartType Type;
		const TCHAR* Name;
		const TCHAR* Maker;
		float Grams;
		TArray<TPair<const TCHAR*, const TCHAR*>> Specs;
	};

	const TArray<FProduct>& Products()
	{
		static const TArray<FProduct> All = {
			{ ERidgePartType::Fork, TEXT("Talus Summit DH fork 203"), TEXT("Talus Components"), 2800.f,
				{ { TEXT("Travel"), TEXT("20.3") }, { TEXT("SpringRate"), TEXT("8") }, { TEXT("CompressionDamping"), TEXT("400") }, { TEXT("ReboundDamping"), TEXT("800") } } },
			{ ERidgePartType::Fork, TEXT("Kessel Ridgeline coil fork 200"), TEXT("Kessel"), 3100.f,
				{ { TEXT("Travel"), TEXT("20") }, { TEXT("SpringRate"), TEXT("9.5") }, { TEXT("CompressionDamping"), TEXT("450") }, { TEXT("ReboundDamping"), TEXT("850") } } },

			{ ERidgePartType::Shock, TEXT("Talus Piston DH shock 250x75"), TEXT("Talus Components"), 1050.f,
				{ { TEXT("CoilSpringRate"), TEXT("450") }, { TEXT("CompressionDamping"), TEXT("3500") }, { TEXT("ReboundDamping"), TEXT("7000") } } },
			{ ERidgePartType::Shock, TEXT("Kessel Coilover DH shock 250x75"), TEXT("Kessel"), 1150.f,
				{ { TEXT("CoilSpringRate"), TEXT("500") }, { TEXT("CompressionDamping"), TEXT("4000") }, { TEXT("ReboundDamping"), TEXT("7500") } } },

			{ ERidgePartType::Handlebar, TEXT("Talus Wide 800 bar and stem"), TEXT("Talus Components"), 450.f,
				{ { TEXT("Width"), TEXT("80") }, { TEXT("Rise"), TEXT("2.5") }, { TEXT("StemLength"), TEXT("5") } } },
			{ ERidgePartType::Handlebar, TEXT("Northline Riser 780 bar and stem"), TEXT("Northline"), 420.f,
				{ { TEXT("Width"), TEXT("78") }, { TEXT("Rise"), TEXT("3.8") }, { TEXT("StemLength"), TEXT("4.5") } } },

			{ ERidgePartType::BrakeLever, TEXT("Talus Grip4 DH brake lever"), TEXT("Talus Components"), 120.f,
				{ { TEXT("MechanicalAdvantage"), TEXT("25") }, { TEXT("BitePoint"), TEXT("0.35") } } },
			{ ERidgePartType::BrakeLever, TEXT("Kessel Stop2 trail brake lever"), TEXT("Kessel"), 105.f,
				{ { TEXT("MechanicalAdvantage"), TEXT("19") }, { TEXT("BitePoint"), TEXT("0.3") } } },

			{ ERidgePartType::BrakeHose, TEXT("Talus Flow hydraulic hose"), TEXT("Talus Components"), 60.f,
				{ { TEXT("Diameter"), TEXT("0.5") }, { TEXT("Stiffness"), TEXT("0.35") } } },
			{ ERidgePartType::BrakeHose, TEXT("Kessel Braided hydraulic hose"), TEXT("Kessel"), 85.f,
				{ { TEXT("Diameter"), TEXT("0.55") }, { TEXT("Stiffness"), TEXT("0.5") } } },

			{ ERidgePartType::Wheel, TEXT("Talus Gravity DH wheel 29"), TEXT("Talus Components"), 2100.f,
				{ { TEXT("Inertia"), TEXT("0.25") } } },
			{ ERidgePartType::Wheel, TEXT("Talus Gravity DH wheel 27.5"), TEXT("Talus Components"), 2300.f,
				{ { TEXT("Inertia"), TEXT("0.23") } } },
			{ ERidgePartType::Wheel, TEXT("Northline Carbon DH wheel 29"), TEXT("Northline"), 1750.f,
				{ { TEXT("Inertia"), TEXT("0.19") } } },
			{ ERidgePartType::Wheel, TEXT("Northline Carbon DH wheel 27.5"), TEXT("Northline"), 1650.f,
				{ { TEXT("Inertia"), TEXT("0.17") } } },

			{ ERidgePartType::Rotor, TEXT("Talus Gravity 203 rotor"), TEXT("Talus Components"), 205.f,
				{ { TEXT("Diameter"), TEXT("20.3") }, { TEXT("Arms"), TEXT("6") } } },
			{ ERidgePartType::Rotor, TEXT("Talus Gravity 220 rotor"), TEXT("Talus Components"), 245.f,
				{ { TEXT("Diameter"), TEXT("22") }, { TEXT("Arms"), TEXT("6") } } },
			{ ERidgePartType::Rotor, TEXT("Kessel Floater 200 rotor"), TEXT("Kessel"), 190.f,
				{ { TEXT("Diameter"), TEXT("20") }, { TEXT("Arms"), TEXT("5") } } },
			{ ERidgePartType::Rotor, TEXT("Northline Trail 180 rotor"), TEXT("Northline"), 150.f,
				{ { TEXT("Diameter"), TEXT("18") }, { TEXT("Arms"), TEXT("5") }, { TEXT("TrackWidth"), TEXT("1.5") } } },

			{ ERidgePartType::Crankset, TEXT("Talus Grit DH crankset"), TEXT("Talus Components"), 820.f,
				{ { TEXT("CrankLength"), TEXT("16.5") }, { TEXT("ChainringTeeth"), TEXT("32") } } },
			{ ERidgePartType::Rotor, TEXT("Talus Gravity 203 rotor"), TEXT("Talus Components"), 205.f,
				{ { TEXT("Diameter"), TEXT("20.3") }, { TEXT("Arms"), TEXT("6") } } },
			{ ERidgePartType::Rotor, TEXT("Talus Gravity 220 rotor"), TEXT("Talus Components"), 245.f,
				{ { TEXT("Diameter"), TEXT("22") }, { TEXT("Arms"), TEXT("6") } } },
			{ ERidgePartType::Rotor, TEXT("Kessel Floater 200 rotor"), TEXT("Kessel"), 190.f,
				{ { TEXT("Diameter"), TEXT("20") }, { TEXT("Arms"), TEXT("5") } } },
			{ ERidgePartType::Rotor, TEXT("Northline Trail 180 rotor"), TEXT("Northline"), 150.f,
				{ { TEXT("Diameter"), TEXT("18") }, { TEXT("Arms"), TEXT("5") }, { TEXT("TrackWidth"), TEXT("1.5") } } },

			{ ERidgePartType::Crankset, TEXT("Kessel Tall DH crankset 170 34T"), TEXT("Kessel"), 860.f,
				{ { TEXT("CrankLength"), TEXT("17") }, { TEXT("ChainringTeeth"), TEXT("34") } } },

			{ ERidgePartType::Pedal, TEXT("Talus Slab flat pedal"), TEXT("Talus Components"), 210.f,
				{ { TEXT("PlatformLength"), TEXT("10") }, { TEXT("PlatformWidth"), TEXT("10.5") } } },
			{ ERidgePartType::Pedal, TEXT("Northline Big Flat pedal"), TEXT("Northline"), 240.f,
				{ { TEXT("PlatformLength"), TEXT("11") }, { TEXT("PlatformWidth"), TEXT("11.5") } } },

			{ ERidgePartType::BottomBracket, TEXT("Talus DH83 bottom bracket"), TEXT("Talus Components"), 110.f, {} },
			{ ERidgePartType::BottomBracket, TEXT("Kessel Ceramic DH83 bottom bracket"), TEXT("Kessel"), 95.f, {} },

			{ ERidgePartType::Chain, TEXT("Talus Link 7 chain"), TEXT("Talus Components"), 280.f, {} },
			{ ERidgePartType::Chain, TEXT("Kessel Link 7 SL chain"), TEXT("Kessel"), 255.f, {} },

			{ ERidgePartType::Cassette, TEXT("Talus DH7 11-25 cassette"), TEXT("Talus Components"), 240.f,
				{ { TEXT("CogTeeth"), TEXT("(11,12,13,15,17,21,25)") } } },
			{ ERidgePartType::Cassette, TEXT("Kessel DH7 11-24 cassette"), TEXT("Kessel"), 225.f,
				{ { TEXT("CogTeeth"), TEXT("(11,12,13,14,16,19,24)") } } },
			{ ERidgePartType::Cassette, TEXT("Northline DH7 10-24 cassette"), TEXT("Northline"), 215.f,
				{ { TEXT("CogTeeth"), TEXT("(10,11,12,14,16,19,24)") } } },

			{ ERidgePartType::Derailleur, TEXT("Talus Shortcage DH7 derailleur"), TEXT("Talus Components"), 280.f,
				{ { TEXT("PulleyTeeth"), TEXT("12") }, { TEXT("PulleyGap"), TEXT("0.5") } } },
			{ ERidgePartType::Derailleur, TEXT("Kessel Clutch DH7 derailleur"), TEXT("Kessel"), 300.f,
				{ { TEXT("PulleyTeeth"), TEXT("14") }, { TEXT("PulleyGap"), TEXT("0.6") } } },

			// Frame step N1: our own 150 mm aluminium four-bar 29er, size M (geometry in RidgeFrame.h).
			{ ERidgePartType::Frame, TEXT("Northline Tamarack 150 frame M"), TEXT("Northline"), 3450.f, {} },
		};
		return All;
	}

	const FProduct* Find(ERidgePartType Type, FName Name)
	{
		return Products().FindByPredicate([Type, Name](const FProduct& Product) { return Product.Type == Type && Name == FName(Product.Name); });
	}
}

TArray<FName> URidgePart::ModelsFor(ERidgePartType Type)
{
	TArray<FName> Names;
	for (const RidgePartCatalogue::FProduct& Product : RidgePartCatalogue::Products())
	{
		if (Product.Type == Type)
		{
			Names.Add(FName(Product.Name));
		}
	}
	return Names;
}

TArray<FName> URidgePart::GetModelOptions() const
{
	return ModelsFor(PartType);
}

void URidgePart::StartAs(const TCHAR* InModel)
{
	Model = FName(InModel);
	AppliedModel = Model;
}

bool URidgePart::SetModel(FName NewModel)
{
	if (!RidgePartCatalogue::Find(PartType, NewModel))
	{
		return false;
	}
	Model = NewModel;
	ApplyModel();
	return true;
}

bool URidgePart::ApplyModel()
{
	if (Model == AppliedModel)
	{
		return false;
	}
	const RidgePartCatalogue::FProduct* Product = RidgePartCatalogue::Find(PartType, Model);
	if (!Product)
	{
		Model = AppliedModel;   // not one of this part's products: keep what is fitted
		return false;
	}
	PartName = Product->Name;
	Maker = Product->Maker;
	MassGrams = Product->Grams;
	Wear = 0.f;   // a new part
	// Each spec is one of the part's own settings, set by its name.
	for (const TPair<const TCHAR*, const TCHAR*>& Spec : Product->Specs)
	{
		if (FProperty* Setting = GetClass()->FindPropertyByName(FName(Spec.Key)))
		{
			Setting->ImportText_InContainer(Spec.Value, this, this, PPF_None);
		}
	}
	AppliedModel = Model;
	return true;
}

bool URidgePart::IsOnBike() const
{
	for (const USceneComponent* Each = this; Each; Each = Each->GetAttachParent())
	{
		if (const URidgePart* Part = Cast<URidgePart>(Each))
		{
			if (!Part->bFitted)
			{
				return false;
			}
		}
	}
	return true;
}
