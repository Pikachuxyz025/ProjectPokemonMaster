// Fill out your copyright notice in the Description page of Project Settings.


#include "GameplayTags/PokemonGameplayTags.h"
#include "GameplayTagsManager.h"

FPokemonGameplayTags FPokemonGameplayTags::GameplayTags;
void FPokemonGameplayTags::InitializeNativeGameplayTags()
{
#pragma region Meta Attributes
	GameplayTags.Attributes_Meta_IncomingDamage = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Attributes.Meta.IncomingDamage"),
		FString("Incoming Damage Meta Attribute")
	);

	GameplayTags.Attributes_Meta_IncomingXP = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Attributes.Meta.IncomingXP"),
		FString("Incoming XP Meta Attribute")
	);
#pragma endregion

#pragma region Stat Attributes

	GameplayTags.Attributes_Vital_Stamina = UGameplayTagsManager::Get().AddNativeGameplayTag(
			FName("Attributes.Vital.Stamina"),
			FString("Current stamina available to the Pokemon")
		);

	GameplayTags.Attributes_Stats_MaxStamina = UGameplayTagsManager::Get().AddNativeGameplayTag(
			FName("Attributes.Stats.MaxStamina"),
			FString("Maximum stamina available to the Pokemon")
		);

	GameplayTags.Attributes_Stats_MaxHP = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Attributes.Stats.MaxHP"),
		FString("The max amount of damage a Pokemon can take before death")
	);

	GameplayTags.Attributes_Stats_Attack = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Attributes.Stats.Attack"),
		FString("Increases Physical Damage")
	);

	GameplayTags.Attributes_Stats_SpecialAttack = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Attributes.Stats.SpecialAttack"),
		FString("Increases Special Damage")
	);

	GameplayTags.Attributes_Stats_Defense = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Attributes.Stats.Defense"),
		FString("Defense against Physical Damage")
	);

	GameplayTags.Attributes_Stats_SpecialDefense = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Attributes.Stats.SpecialDefense"),
		FString("Defense Against Special Damage")
	);

	GameplayTags.Attributes_Stats_Speed = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Attributes.Stats.Speed"),
		FString("How fast is the Pokemon's mobility")
	);

	GameplayTags.Attributes_Stats_XP = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Attributes.Stats.XP"),
		FString("The amount of experience the pokemon has")
	);

	GameplayTags.Attributes_Stats_FriendshipLevel = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Attributes.Stats.FriendshipLevel"),
		FString("The level of affection the pokemon has for the trainer")
	);

	GameplayTags.Attributes_Secondary_ExertionChance = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Attributes.Secondary.ExertionChance"),
		FString("The chance the pokemon has to add a unique effect to their moves as well as gain exp upon using them") 
	);

	GameplayTags.Attributes_Stats_Level = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Attributes.Stats.Level"),
		FString("THe current level of the Pokemon")
	);

	GameplayTags.Attributes_Vital_HP = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Attributes.Vital.HP"),
		FString("Amount of damage a player can take before death")
	);

	GameplayTags.Attributes_Vital_PP = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Attributes.Vital.PP"),
		FString("Amount of energy the pokemon has to do their moves")
	);
#pragma endregion

#pragma region Damage Response Tags

	GameplayTags.Damage_Response_Stun = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Damage.Response.Stun"),
		FString("Pokemon will become immobilized for a second when hit")
	);

	GameplayTags.Damage_Response_Stagger = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Damage.Response.Stagger"),
		FString("Pokemon will lose balance for a second when hit")
	);

	GameplayTags.Damage_Response_HitReaction = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Damage.Response.HitReaction"),
		FString("Pokemon will take a hit react")
	);

	GameplayTags.Damage_Response_Knockback = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Damage.Response.Knockback"),
		FString("Pokemon will be blown away by the hit")
	);
#pragma endregion

#pragma region Ability Events

	GameplayTags.Event_Ability_FireProjectile = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Event.Ability.FireProjectile"),
		FString("Animation timing event for firing a projectile during an ability montage")
	);

	GameplayTags.Event_Ability_Window_Begin = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Event.Ability.Window.Begin"),
		FString("Animation timing event fired when an ability window begins")
	);

	GameplayTags.Event_Ability_Window_End = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Event.Ability.Window.End"),
		FString("Animation timing event fired when an ability window ends")
	);

#pragma endregion

#pragma region Ability Windows

	GameplayTags.Ability_Window = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Ability.Window"),
		FString("Root tag for authored ability montage timing windows")
	);

	GameplayTags.Ability_Window_Startup = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Ability.Window.Startup"),
		FString("Ability startup or anticipation window")
	);

	GameplayTags.Ability_Window_Active = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Ability.Window.Active"),
		FString("Ability active/contact window")
	);

	GameplayTags.Ability_Window_Recovery = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Ability.Window.Recovery"),
		FString("Ability recovery window")
	);

	GameplayTags.Ability_Window_Cancel = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Ability.Window.Cancel"),
		FString("Window where the ability can be cancelled or chained")
	);

	GameplayTags.Ability_Window_Dodge = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Ability.Window.Dodge"),
		FString("Window where dodging is allowed")
	);

	GameplayTags.Ability_Window_Clashable = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Ability.Window.Clashable"),
		FString("Window where this move can participate in a clash")
	);

	GameplayTags.Ability_Window_Tradeable = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Ability.Window.Tradeable"),
		FString("Window where this move can participate in a trade")
	);

#pragma endregion

#pragma region Status Effect

	GameplayTags.Damage_Status_Burned = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Damage.Status.Burned"),
		FString("Halves Attack, Does Continuous Damage")
	);

	GameplayTags.Damage_Status_Frostbit = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Damage.Status.Frostbit"),
		FString("Halves Defense, Does Continuous Damage")
	);

	GameplayTags.Damage_Status_Paralyzed = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Damage.Status.Paralyzed"),
		FString("Halves Speed, Can occasionally stun")
	);

	GameplayTags.Damage_Status_Poisoned = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Damage.Status.Poisoned"),
		FString("Does Continuous Damage, Can be amplified")
	);

	GameplayTags.Damage_Status_Sleep = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Damage.Status.Sleep"),
		FString("Pokemon becomes immobile")
	);
#pragma endregion

#pragma region Input Tags

	GameplayTags.InputTag_1 = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("InputTag.1"),
		FString("Input Tag for 1 key")
	);
	GameplayTags.InputTag_2 = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("InputTag.2"),
		FString("Input Tag for 2 key")
	);
	GameplayTags.InputTag_3 = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("InputTag.3"),
		FString("Input Tag for 3 Key")
	);

	GameplayTags.InputTag_4 = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("InputTag.4"),
		FString("Input Tag for 4 Key")
	);

	GameplayTags.InputTag_Dodge = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("InputTag.Dodge"),
		FString("Input Tag for the Dodge Key")
	);

	GameplayTags.InputTag_Dodge_Left = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("InputTag.Dodge.Left"),
		FString("Input Tag for Dodging Left")
	);

	GameplayTags.InputTag_Dodge_Right = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("InputTag.Dodge.Right"),
		FString("Input Tag for Dodging Right")
	);

	GameplayTags.InputTag_Dodge_Forward = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("InputTag.Dodge.Forward"),
		FString("Input Tag for Dodging Forward")
	);

	GameplayTags.InputTag_Dodge_Backward = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("InputTag.Dodge.Backward"),
		FString("Input Tag for Dodging Backward")
	);
#pragma endregion

#pragma region Move Actions
	
	GameplayTags.PokemonMoves_MoveAction_Melee = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("PokemonMoves.MoveAction.Melee"),
		FString("Pokemon goes to an ideal range and hits the target")
	);

	GameplayTags.PokemonMoves_MoveAction_Projectile = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("PokemonMoves.MoveAction.Projectile"),
		FString("Pokemon fires off a projectile at target")
	);

	GameplayTags.PokemonMoves_MoveAction_Ramming = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("PokemonMoves.MoveAction.Ramming"),
		FString("Pokemon has to run into or through the target")
	);

	GameplayTags.PokemonMoves_MoveAction_Environment = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("PokemonMoves.MoveAction.Environment"),
		FString("Pokemon adds an effect that changes the field")
	);

	GameplayTags.PokemonMoves_MoveAction_Stats = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("PokemonMoves.MoveAction.Stats"),
		FString("Pokemon add a stat change")
	);

	GameplayTags.PokemonMoves_MoveAction_Dodging = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("PokemonMoves.MoveAction.Dodging"),
		FString("Pokemon opts to avoid a move or dodge")
	);
#pragma endregion

#pragma region Combat Sockets
	GameplayTags.CombatSocket_Projectile = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("CombatSocket.Projectile"),
		FString("Default Projectile Socket")
	);

	GameplayTags.CombatSocket_Melee = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("CombatSocket.Melee"),
		FString("Default Melee Combat Socket")
	);

	GameplayTags.CombatSocket_Melee_RightHand = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("CombatSocket.Melee.RightHand"),
		FString("Right Hand Combat Socket")
	);

	GameplayTags.CombatSocket_Melee_LeftHand = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("CombatSocket.Melee.LeftHand"),
		FString("Left Hand Combat Socket")
	);

	GameplayTags.CombatSocket_Melee_Tail = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("CombatSocket.Melee.Tail"),
		FString("Tail Combat Socket")
	);
#pragma endregion

#pragma region Move Types

	GameplayTags.PokemonMoves_MoveType_Physical = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("PokemonMoves.MoveType.Physical"),
		FString("Moves that account for Attack and Defense")
	);

	GameplayTags.PokemonMoves_MoveType_Special = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("PokemonMoves.MoveType.Special"),
		FString("Moves that account for Special Attack and Special Defense")
	);

	GameplayTags.PokemonMoves_MoveType_Status = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("PokemonMoves.MoveType.Status"),
		FString("Moves that account for stat or status changes")
	);
#pragma endregion

#pragma region Abilities Status
	GameplayTags.Abilities_Status_Eligible = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Abilities.Status.Eligible"),
		FString("Eligible Ability Tag Status")
	);

	GameplayTags.Abilities_Status_Unlocked = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Abilities.Status.Unlocked"),
		FString("Unlocked Ability Tag Status")
	);

	GameplayTags.Abilities_Status_Locked = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Abilities.Status.Locked"),
		FString("Locked Ability Tag Status")
	);

	GameplayTags.Abilities_Status_Equipped = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Abilities.Status.Equipped"),
		FString("Equipped Ability Tag Status")
	);
#pragma endregion

#pragma region Pokemon Moves
GameplayTags.Abilities_IronDefense = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Abilities.IronDefense"),
		FString("Iron Defense Ability Tag")
	);

GameplayTags.Abilities_TestMove = UGameplayTagsManager::Get().AddNativeGameplayTag(
	FName("Abilities.TestMove"),
	FString("Test Move Ability Tag")
);

GameplayTags.Abilities_RockSlide = UGameplayTagsManager::Get().AddNativeGameplayTag(
	FName("Abilities.RockSlide"),
	FString("Rock Slide Ability Tag")
);

	GameplayTags.Abilities_MachPunch = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Abilities.MachPunch"),
		FString("Mach Punch Ability Tag")
	);

	GameplayTags.Abilities_FlashCannon = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Abilities.FlashCannon"),
		FString("FlashCannon Ability Tag")
	);

	GameplayTags.Abilities_Flamethrower = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Abilities.Flamethrower"),
		FString("Flamethrower Ability Tag")
	);

	GameplayTags.Abilities_QuickAttack = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Abilities.QuickAttack"),
		FString("Quick Attack Ability Tag")
	);

	GameplayTags.Abilities_Thunderbolt = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Abilities.Thunderbolt"),
		FString("Thunderbolt Ability Tag")
	);

	GameplayTags.Abilities_Bite = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Abilities.Bite"),
		FString("Bite Ability Tag")
	);

	GameplayTags.Abilities_AuraSphere = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Abilities.AuraSphere"),
		FString("Aura Sphere Ability Tag")
	);

	GameplayTags.Abilities_DoubleTeam = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Abilities.DoubleTeam"),
		FString("Double Team Ability Tag")
	);

	GameplayTags.Abilities_Dig = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Abilities.Dig"),
		FString("Dig Ability Tag")
	);

	GameplayTags.Abilities_Nuzzle = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Abilities.Nuzzle"),
		FString("Nuzzle Ability Tag")
	);

	GameplayTags.Abilities_BulletPunch = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Abilities.BulletPunch"),
		FString("Bullet Punch Ability Tag")
	);

	GameplayTags.Abilities_Earthquake = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Abilities.Earthquake"),
		FString("Earthquake Ability Tag")
	);

	GameplayTags.Abilities_IronTail = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Abilities.IronTail"),
		FString("IronTail Ability Tag")
	);

	GameplayTags.Abilities_BulletSeed = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Abilities.BulletSeed"),
		FString("Bullet Seed Ability Tag")
	);

	GameplayTags.Abilities_AirCutter = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Abilities.AirCutter"),
		FString("Air Cutter Ability Tag")
	);
#pragma endregion

#pragma region Spawn Points
GameplayTags.SpawnPoint_Trees = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("SpawnPoint.Trees"),
		FString("Has tree locations as the Pokemon's spawn point")
	);

	GameplayTags.SpawnPoint_Bushes = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("SpawnPoint.Bushes"),
		FString("Has Bushes locations as the Pokemon's spawn point")
	);

	GameplayTags.SpawnPoint_ComeOnOut = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("SpawnPoint.ComeOnOut"),
		FString("Spawns from the trainer's pokeball")
	);
#pragma endregion

#pragma region Debuff
GameplayTags.Debuff_Damage = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Debuff.Damage"),
		FString("Debuff Damage")
	);

	GameplayTags.Debuff_Chance = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Debuff.Chance"),
		FString("Debuff Chance")
	);

	GameplayTags.Debuff_Frequency = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Debuff.Frequency"),
		FString("Debuff Frequency")
	);
#pragma endregion

#pragma region Buff
	GameplayTags.Buff_Duration = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Buff.Duration"),
		FString("Buff Duration")
	);

	GameplayTags.Buff_DamageMultiplier = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Buff.DamageMultiplier"),
		FString("Buff Damage Multiplier")
	);

	GameplayTags.Buff_Chance = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Buff.Chance"),
		FString("Buff Chance")
	);

	GameplayTags.Buff_Frequency = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Buff.Frequency"),
		FString("Buff Frequency")
	);

	GameplayTags.Buff_Duration = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Buff.Duration"),
		FString("Buff Duration")
	);
#pragma endregion

#pragma region Cooldowns

	GameplayTags.Cooldown = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Cooldown"),
		FString("Standard Cooldown Tag")
	);

GameplayTags.Cooldown_InputTag = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Cooldown.InputTag"),
		FString("Standard Input Cooldown Tag")
	);

	GameplayTags.Data_PowerPointCost = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Data.PowerPointCost"),
		FString("Power Point	 Cost Tag")
	);

	GameplayTags.Data_CooldownDuration = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Data.CooldownDuration"),
		FString("Cooldown Duration Tag")
	);

	GameplayTags.Data_StaminaCost = UGameplayTagsManager::Get().AddNativeGameplayTag(
			FName("Data.StaminaCost"),
			FString("Immediate stamina cost of an action")
		);

	GameplayTags.Data_StaminaDrainPerSecond = UGameplayTagsManager::Get().AddNativeGameplayTag(
			FName("Data.StaminaDrainPerSecond"),
			FString("Sustained stamina drain per second")
		);

	GameplayTags.Cooldown_InputTag_1 = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Cooldown.InputTag.1"),
		FString("Cooldown Tag For Slot 1")
	);

	GameplayTags.Cooldown_InputTag_2 = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Cooldown.InputTag.2"),
		FString("Cooldown Tag For Slot 2")
	);

	GameplayTags.Cooldown_InputTag_3 = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Cooldown.InputTag.3"),
		FString("Cooldown Tag For Slot 3")
	);

	GameplayTags.Cooldown_InputTag_4 = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Cooldown.InputTag.4"),
		FString("Cooldown Tag For Slot 4")
	);
#pragma endregion

#pragma region XP
GameplayTags.XP_Fluctuating = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("XP.Fluctuating"),
		FString("XP Gain Fluctuating Tag")
	);

	GameplayTags.XP_Slow = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("XP.Slow"),
		FString("XP Gain Slow Tag")
	);

	GameplayTags.XP_MediumSlow = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("XP.MediumSlow"),
		FString("XP Gain MediumSlow Tag")
	);

	GameplayTags.XP_Fast = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("XP.Fast"),
		FString("XP Gain Fast Tag")
	);

	GameplayTags.XP_MediumFast = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("XP.MediumFast"),
		FString("XP Gain Medium Fast Tag")
	);

	GameplayTags.XP_Erratic = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("XP.Erratic"),
		FString("XP Gain Erratic Tag")
	);
#pragma endregion

#pragma region AI Decisions

	GameplayTags.AI_Decision_Combat = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("AI.Decision.Combat"),
		FString("Root combat decision tag")
	);

	GameplayTags.AI_Decision_Combat_Idle = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("AI.Decision.Combat.Idle"),
		FString("AI chooses to remain idle during combat")
	);

	GameplayTags.AI_Decision_Combat_Engage = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("AI.Decision.Combat.Engage"),
		FString("AI chooses to engage the enemy")
	);

	GameplayTags.AI_Decision_Combat_Defensive = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("AI.Decision.Combat.Defensive"),
		FString("AI chooses a defensive combat posture")
	);

	GameplayTags.AI_Decision_Combat_Flee = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("AI.Decision.Combat.Flee"),
		FString("AI decides to flee from combat")
	);

#pragma endregion

	GameplayTags.Projectiles_Categories = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Projectiles.Categories"),
		FString("Root tag for Projectile Categories")
	);

	GameplayTags.Projectiles_Categories_FireShot = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Projectiles.Categories.FireShot"),
		FString("Projectile Fired")
	);

	GameplayTags.Projectiles_Categories_FireShot_Single = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Projectiles.Categories.FireShot.Single"),
		FString("Single Mesh Projectile (e.g., Aura Sphere, Shadow Ball)")
	);

	GameplayTags.Projectiles_Categories_FireShot_Spread = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Projectiles.Categories.FireShot.Spread"),
		FString("Fixed angular spread (e.g., Swift)")
	);

	GameplayTags.Projectiles_Categories_FireShot_Burst = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Projectiles.Categories.FireShot.Burst"),
		FString("Fires all projectiles at once, shotgun")
	);

	GameplayTags.Projectiles_Categories_FireShot_Sequential = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Projectiles.Categories.FireShot.Sequential"),
		FString("Fires projectiles one after another")
	);

	GameplayTags.Projectiles_Categories_Beam = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Projectiles.Categories.Beam"),
		FString("Beam & Linear Attacks")
	);
	
	GameplayTags.Projectiles_Categories_Beam_Linear = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Projectiles.Categories.Beam.Linear"),
		FString("Straight line beam (Hyper Beam)")
	);

	GameplayTags.Projectiles_Categories_Beam_Sweep = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Projectiles.Categories.Beam.Sweep"),
		FString("Beam sweeps horizontally or vertically (Flamethrower)")
	);

	GameplayTags.Projectiles_Categories_Beam_Piercing = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Projectiles.Categories.Beam.Piercing"),
		FString("Beam passes through targets")
	);

	GameplayTags.Projectiles_Categories_AOE = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Projectiles.Categories.AOE"),
		FString("Area-Of-Effect (AOE)")
	);
	
	GameplayTags.Projectiles_Categories_AOE_Radial = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Projectiles.Categories.AOE.Radial"),
		FString("Circular area around user (Dazzling Gleam)")
	);

	GameplayTags.Projectiles_Categories_AOE_Ring = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Projectiles.Categories.AOE.Ring"),
		FString("Expanding ring wave (Water Pulse)")
	);

	GameplayTags.Projectiles_Categories_AOE_Cone = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Projectiles.Categories.AOE.Cone"),
		FString("AOE cone forward (Hyper Voice)")
	);

	GameplayTags.Projectiles_Categories_AOE_Linger = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Projectiles.Categories.AOE.Linger"),
		FString("Zone persists after activation (Lava Plume)")
	);

	GameplayTags.Projectiles_Categories_Environment = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Projectiles.Categories.Environment"),
		FString("Environment or Drop-Type Moves")
	);

	GameplayTags.Projectiles_Categories_Environment_Drop = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Projectiles.Categories.Environment.Drop"),
		FString("Objects fall from above (Rock Slide, Thunder)")
	);

	GameplayTags.Projectiles_Categories_Environment_Erupt = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Projectiles.Categories.Environment.Erupt"),
		FString("Generate beams from a grounded source")
	);

	GameplayTags.Projectiles_Categories_Environment_Rain = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Projectiles.Categories.Environment.Rain"),
		FString("Continuous drop over time")
	);

#pragma region Target Points

	GameplayTags.Target_Point_Head = UGameplayTagsManager::Get().AddNativeGameplayTag(
			FName("Target.Point.Head"),
			FString("Primary head strike point")
		);

	GameplayTags.Target_Point_Torso = UGameplayTagsManager::Get().AddNativeGameplayTag(
			FName("Target.Point.Torso"),
			FString("Primary torso strike point")
		);

	GameplayTags.Target_Point_Rear = UGameplayTagsManager::Get().AddNativeGameplayTag(
			FName("Target.Point.Rear"),
			FString("Rear body strike point")
		);

	GameplayTags.Target_Point_Left = UGameplayTagsManager::Get().AddNativeGameplayTag(
			FName("Target.Point.Left"),
			FString("Generic left-side strike point")
		);

	GameplayTags.Target_Point_Right = UGameplayTagsManager::Get().AddNativeGameplayTag(
			FName("Target.Point.Right"),
			FString("Generic right-side strike point")
		);

#pragma endregion

	GameplayTags.Projectiles_Modifier = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Projectiles.Modifier"),
		FString("Hyprid Control Tags. Modifiers that change how a move behaves")
	);

	GameplayTags.Projectiles_Modifier_MultiHit = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Projectiles.Modifier.MultiHit"),
		FString("Move hits multiple times upon contact")
	);

	GameplayTags.Projectiles_Modifier_Charge = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Projectiles.Modifier.Charge"),
		FString("Move requires charging before execution (Solar Beam)")
	);

	GameplayTags.Projectiles_Modifier_Continuous = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Projectiles.Modifier.Continuous"),
		FString("Move continues as long as input is held (Surf)")
	);

	GameplayTags.Projectiles_Modifier_Bounce = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Projectiles.Modifier.Bounce"),
		FString("Move bounces between multiple targets (Thunder)")
	);

	GameplayTags.Projectiles_Modifier_Tracking = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Projectiles.Modifier.Tracking"),
		FString("User move to follow target before or as they're firing. Motion Warping")
	);

	GameplayTags.Projectiles_Modifier_Reflectable = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Projectiles.Modifier.Reflectable"),
		FString("Move can be reflected by abilities like Magic Coat")
	);

	GameplayTags.Projectiles_Modifier_Combustable = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Projectiles.Modifier.Combustable"),
		FString("Projectile Separates into multiple projectiles after a certain timer")
	);

	GameplayTags.Projectiles_Modifier_Homing = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Projectiles.Modifier.Homing"),
		FString("Projectile homes in on target after being fired")
	);

	GameplayTags.Projectiles_Modifier_Scatter = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Projectiles.Modifier.Scatter"),
		FString("Projectile fires in a scattered direction")
	);

	GameplayTags.Projectiles_Modifier_Latch = UGameplayTagsManager::Get().AddNativeGameplayTag(
		FName("Projectiles.Modifier.Latch"),
		FString("Modifies the projectile to spawn a latching effect upon the target (leech seed, string shot)")
	);

	GameplayTags.InputsToCooldowns.Add(GameplayTags.InputTag_1, GameplayTags.Cooldown_InputTag_1);
	GameplayTags.InputsToCooldowns.Add(GameplayTags.InputTag_2, GameplayTags.Cooldown_InputTag_2);
	GameplayTags.InputsToCooldowns.Add(GameplayTags.InputTag_3, GameplayTags.Cooldown_InputTag_3);
	GameplayTags.InputsToCooldowns.Add(GameplayTags.InputTag_4, GameplayTags.Cooldown_InputTag_4);
	GameplayTags.CooldownsToInputs.Add(GameplayTags.Cooldown_InputTag_1, GameplayTags.InputTag_1);
	GameplayTags.CooldownsToInputs.Add(GameplayTags.Cooldown_InputTag_2, GameplayTags.InputTag_2);
	GameplayTags.CooldownsToInputs.Add(GameplayTags.Cooldown_InputTag_3, GameplayTags.InputTag_3);
	GameplayTags.CooldownsToInputs.Add(GameplayTags.Cooldown_InputTag_4, GameplayTags.InputTag_4);
}
