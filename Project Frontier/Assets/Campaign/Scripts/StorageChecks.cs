#if UNITY_EDITOR
using System;
using UnityEngine;
using Random = UnityEngine.Random;

namespace Frontier.Campaign
{
    public static partial class Storage
    {
        static void VerifyRecycling()
        {
            static void Check(bool success, string detail)
            {
                if (!success) throw new InvalidOperationException("Frontier / Recycling / " + detail);
            }
            var library = Resources.Load<GearLibrary>("GearLibrary");
            var bag = GearBag.Read(library, "");
            var stock = bag.stock = new BaseStock { credits = 137, premium = 5 };
            bag.Restore(100);
            Release(bag);
            var active = bag.Current;
            Check(RecyclingGuard(bag, new BenchItem(active), 100) == Protection.Loadout, "active");
            var starter = bag.Add(GearLibrary.Starter(FrontierRole.Assault), Grade.Common);
            var initial = new BenchItem(starter);
            Check(RecyclingGuard(bag, initial, 100) == Protection.Starter, "last starter");
            var dupe = bag.Add(starter.id, Grade.Common);
            var order = new RecycleQuote(bag, new BenchItem(dupe));
            dupe.sideMask = 1 << 19;
            Check(!order.Apply(bag, 100), "preset changed");
            dupe.sideMask = 0;
            dupe.work.fitting = 1;
            Check(!order.Apply(bag, 100) && stock.TotalMaterials == 0, "stale quote");
            dupe.work.fitting = 0;
            Check(order.Apply(bag, 100) && !order.Apply(bag, 100) && stock.quantities[0] == 2 &&
                !new RecycleQuote(bag, initial).Apply(bag, 100), "duplicate and double tap");

            var gun = bag.Add(active.id, Grade.Epic);
            gun.stars = 3;
            bag.items.Remove(gun);
            bag.items.Insert(0, gun);
            bag.active = bag.items.IndexOf(active);
            order = new RecycleQuote(bag, new BenchItem(gun));
            Check(!order.Apply(bag, 1) && order.Apply(bag, 100) && bag.Current == active &&
                stock.materials[3] == 5 && stock.quantities[24] == 5, "level, active index and fused stars");

            var armor = new ArmorCopy(4, 5, ArmorWeight.Light);
            stock.AddPiece(armor);
            order = new RecycleQuote(bag, new BenchItem(armor));
            armor.roles = 1 << 19;
            Check(!order.Apply(bag, 100), "parked armor");
            armor.roles = 0;
            while (Used(bag) < Capacity(stock)) bag.Add(active.id, Grade.Common);
            var incoming = new ArmorCopy(2, 1);
            stock.cargo.outfits.Add(incoming);
            Check(order.Apply(bag, 100) && !order.Apply(bag, 100) && bag.Armor.Contains(incoming) &&
                !bag.Armor.Contains(armor) && stock.Pieces(4, 5) == 0 && stock.armor[5] == 0 &&
                stock.Pieces(2, 1) == 1 && stock.armor[1] == 1, "counts and incoming armor");
            Check(Used(bag) == Capacity(stock) && stock.cargo.pending[40] == 3 &&
                stock.materials[5] == 3 && stock.TotalMaterials == 10, "full backpack");

            var restored = GearBag.Read(library, JsonUtility.ToJson(bag));
            restored.stock = JsonUtility.FromJson<BaseStock>(JsonUtility.ToJson(stock));
            restored.Restore(100);
            Release(restored);
            Check(restored.stock.TotalMaterials == 10 && restored.stock.credits == 137 && restored.stock.premium == 5 &&
                restored.stock.Pieces(2, 1) == 1 && restored.Current.id == active.id && Spend(restored.stock, 10) &&
                Waiting(restored.stock) == 0, "reload and exact spend");
            Debug.Log("Frontier / Recycling / OK / weapon, armor, level, preset, stale quote, starter, overflow, reload");
        }

        public static void VerifyStorage()
        {
            static void Expect(bool ok, string detail)
            {
                if (!ok) throw new InvalidOperationException("Frontier / Storage / " + detail);
            }

            VerifyRecycling();
            var stock = new BaseStock();
            var bag = new GearBag { stock = stock };
            bag.items.Add(new GearCopy { id = "Aurora", mainMask = 1 });
            stock.materials[0] = 451;
            Release(bag);
            Expect(Capacity(stock) == 10 && Used(bag) == 10 && stock.quantities[0] == 450 &&
                Waiting(stock) == 1, "legacy materials and backpack");
            Expect(!Spend(stock, 452) && !Spend(stock, -1) && stock.TotalMaterials == 451, "overspend");
            stock.credits = 80;
            Expect(Outpost.Upgrade(stock, Facility.Warehouse, 0) && stock.credits == 0, "first warehouse");
            Release(bag);
            Expect(Capacity(stock) == 30 && Waiting(stock) == 0 &&
                stock.TotalMaterials == 441 && stock.quantities[0] == 441, "first delivery");
            Expect(Spend(stock, 441), "empty warehouse");
            stock.materials[0] = 52;
            stock.quantities[0] = 51;
            stock.quantities[1] = 1;
            Release(bag);
            Expect(Used(bag) == 4, "stack by variant");
            Expect(Spend(stock, 1) && Used(bag) == 3, "cross stack boundary");
            stock.materials[5] = stock.quantities[46] = 3;
            Expect(Spend(stock, 52) && stock.materials[0] == 0 && stock.quantities[46] == 2,
                "consume common first and reach last variant");

            stock = new BaseStock();
            bag.stock = stock;
            while (bag.items.Count < 11) bag.items.Add(new GearCopy { id = "Aurora" });
            stock.credits = 80;
            stock.materials[0] = 10;
            Release(bag);
            Expect(Used(bag) == 11 && bag.Current.mainMask == 1 && Waiting(stock) == 10,
                "legacy gear retained");
            Expect(Outpost.Upgrade(stock, Facility.Warehouse, 0) && stock.TotalMaterials == 0 &&
                Waiting(stock) == 0, "construction with overflow only");

            var random = Random.state;
            try
            {
                Random.InitState(17122026);
                stock = new BaseStock();
                bag.stock = stock;
                bag.items.RemoveAt(10);
                bag.library = Resources.Load<GearLibrary>("GearLibrary");
                int pieces = 0, equipment = 0, credits = 0, premium = 0;
                for (int i = 0; i < 100; i++)
                {
                    var chest = new RoundChest(bag, 18, 40, 100);
                    stock.Deposit(new[] { 1, 1, 1, 1, 1, 1 }, chest);
                    Settle(bag, chest);
                    Settle(bag, chest);
                    credits += chest.credits;
                    premium += chest.premium;
                    if (chest.armorType >= 0) pieces++;
                    if (chest.weapon != null) equipment++;
                    if (chest.module != null) equipment++;
                }
                Expect(Used(bag) == 10 && bag.Armor.Count == 0 && pieces > 0 && equipment > 0 &&
                    Waiting(stock) == 600 + equipment + pieces && stock.TotalMaterials == 600 &&
                    stock.credits == credits && stock.premium == premium, "all rewards saved at capacity");
                stock = JsonUtility.FromJson<BaseStock>(JsonUtility.ToJson(stock));
                bag.stock = stock;
                Release(bag);
                Expect(stock.cargo.items.Count == equipment && stock.cargo.outfits.Count == pieces &&
                    Waiting(stock) == 600 + equipment + pieces, "delivery reload");
                bag.items.RemoveAt(9);
                Release(bag);
                Expect(Used(bag) == 10 && Waiting(stock) == 599 + equipment + pieces, "single slot release");
                var partSlot = new Slot { armor = stock.cargo.outfits[0] };
                var spareSlot = new Slot { gear = bag.items[9] };
                Expect(!Exchange(bag, partSlot, new Slot { gear = bag.Current }), "active protected");
                spareSlot.gear.sideMask = 32;
                Expect(!Exchange(bag, partSlot, spareSlot), "parked preset protected");
                spareSlot.gear.sideMask = 0;
                Expect(Exchange(bag, partSlot, spareSlot) && bag.Armor.Contains(partSlot.armor) &&
                    !Exchange(bag, partSlot, spareSlot) && Used(bag) == 10, "swap exactly once");
                var baseData = Outpost.Ensure(stock);
                baseData.levels[(int)Facility.Command] = baseData.levels[(int)Facility.Warehouse] = 20;
                Release(bag);
                Release(bag);
                Expect(Capacity(stock) == 600 && Used(bag) <= 600 && Waiting(stock) == 0 &&
                    bag.items.Count == 9 + equipment && bag.Armor.Count == pieces &&
                    bag.Current.mainMask == 1, "max level and equipped copy");
                var recorded = new int[36];
                foreach (var part in bag.Armor) recorded[part.type * 6 + part.grade]++;
                for (int i = 0; i < recorded.Length; i++)
                    Expect(stock.armorPieces[i] == recorded[i], "armor counter " + i);
                Expect(Spend(stock, 600) && Used(bag) == 9 + equipment + pieces, "no material duplication");
            }
            finally { Random.state = random; }
            Debug.Log("Frontier / Storage / OK / backpack, 30–600 slots, 47 variants and 100 chests");
        }
    }
}
#endif
