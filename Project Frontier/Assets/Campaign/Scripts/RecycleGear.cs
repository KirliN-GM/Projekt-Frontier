using System;

namespace Frontier.Campaign
{
public static partial class Storage
{
    internal enum Protection { None, Loadout, Starter, Level, Unavailable, Favorite }

    // One quote refers to the selected copy, never to an index or a model ID.
    // Presets for unequipped pilots also occupy bits in the assignment masks.
    internal static Protection RecyclingGuard(GearBag bag, BenchItem item, int level)
    {
        if (bag?.stock == null || bag.items == null || (uint)bag.active >= bag.items.Count ||
            !bag.library || (item.gun == null && item.part == null) ||
            (uint)item.Grade >= 6 || (uint)item.Stars > 5)
            return Protection.Unavailable;
        if (item.Favorite) return Protection.Favorite;
        if (item.IsArmor)
        {
            var part = item.part;
            var stock = bag.stock;
            if ((uint)part.type >= 6 || stock.outfits == null || !stock.outfits.Contains(part) ||
                stock.cargo?.outfits?.Contains(part) == true || stock.armor?.Length != 6 ||
                stock.armorPieces?.Length != 36 || stock.armor[part.grade] <= 0 ||
                stock.armorPieces[part.type * 6 + part.grade] <= 0)
                return Protection.Unavailable;
            if (part.roles != 0) return Protection.Loadout;
            return part.RequiredLevel > level ? Protection.Level : Protection.None;
        }

        var gun = item.gun;
        if (!bag.items.Contains(gun) || bag.stock.cargo?.items?.Contains(gun) == true ||
            bag.library.Find(gun.id)?.IsWeapon != true) return Protection.Unavailable;
        if (!Spare(bag, gun)) return Protection.Loadout;
        // Restore() may generate an absent starter for free on a class switch.
        // Keep one common copy of every starter to prevent infinite salvage.
        if (gun.grade == Grade.Common)
        {
            for (int i = 0; i < PlayerProgression.ClassCount; i++)
            {
                if (GearLibrary.Starter((FrontierRole)i) != gun.id) continue;
                if (!bag.items.Exists(g => g != gun && g.id == gun.id && g.grade == Grade.Common))
                    return Protection.Starter;
                break;
            }
        }
        return bag.RequiredLevel(gun) > level ? Protection.Level : Protection.None;
    }

    internal readonly struct RecycleQuote
    {
        readonly GearBag owner;
        readonly BaseStock stock;
        readonly BenchItem item;
        readonly string model;
        readonly int type, stars, grade;
        readonly ArmorWeight weight;
        readonly ArmoryWork work;

        internal int Units => (grade >= (int)Grade.Epic ? 3 : 2) + Math.Max(0, stars - 1);
        internal int Material => grade * 8;

        internal RecycleQuote(GearBag bag, BenchItem selection)
        {
            owner = bag;
            stock = bag.stock;
            item = selection;
            model = item.gun?.id;
            type = item.part?.type ?? -1;
            weight = item.part?.weight ?? ArmorWeight.Medium;
            stars = item.Stars;
            grade = (int)item.Grade;
            work = item.Work;
        }

        internal bool Apply(GearBag bag, int level)
        {
            if (bag == null || owner != bag || stock != bag.stock ||
                RecyclingGuard(bag, item, level) != Protection.None ||
                item.gun?.id != model || (item.part?.type ?? -1) != type ||
                (item.part?.weight ?? ArmorWeight.Medium) != weight ||
                item.Stars != stars || (int)item.Grade != grade || !work.Equals(item.Work) ||
                stock.materials?.Length != 6) return false;

            // Credit the same grade in the existing delivery queue. A freed
            // shelf may already be owed to another weapon or piece of armor.
            long total = Units;
            foreach (int balance in stock.materials)
            {
                if (balance < 0) return false;
                total += balance;
            }
            if (total > int.MaxValue) return false;
            var queue = Prepare(stock);
            int slot = Material;
            long actual = 0;
            for (int i = slot; i < slot + StockIcons.Count(grade); i++)
            {
                if (stock.quantities[i] < 0 || queue.pending[i] < 0) return false;
                actual += (long)stock.quantities[i] + queue.pending[i];
            }
            if (actual != stock.materials[grade]) return false;

            if (item.IsArmor)
            {
                stock.outfits.Remove(item.part);
                stock.armorPieces[type * 6 + grade]--;
                stock.armor[grade]--;
            }
            else
            {
                var active = bag.Current;
                bag.items.Remove(item.gun);
                bag.active = bag.items.IndexOf(active);
            }
            queue.pending[slot] += Units;
            stock.materials[grade] += Units;
            Release(bag);
            return true;
        }
    }
}
}
