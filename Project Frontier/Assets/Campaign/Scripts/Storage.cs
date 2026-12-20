using System;
using System.Collections.Generic;

namespace Frontier.Campaign
{
    // Part of BaseStock, so a save retains the exact rolled copies, not a reroll.
    [Serializable]
    public sealed class StorageQueue
    {
        public int[] pending = new int[47];
        public List<GearCopy> items = new();
        public List<ArmorCopy> outfits = new();
        public bool armorNext;
    }

    public static partial class Storage
    {
        public const int Stack = 50;
        const int Backpack = 10;

        public static int Capacity(BaseStock stock)
        {
            int level = Outpost.Level(stock, Facility.Warehouse);
            return level == 0 ? Backpack : Outpost.Slots(level);
        }

        static int Stacks(int count) => count <= 0 ? 0 : 1 + (count - 1) / Stack;

        public static int Used(GearBag bag)
        {
            Prepare(bag.stock);
            int slots = bag.items.Count + bag.Armor.Count;
            foreach (int count in bag.stock.quantities) slots += Stacks(count);
            return slots;
        }

        public static int Waiting(BaseStock stock)
        {
            var queue = stock.cargo;
            if (queue == null) return 0;
            int units = (queue.items?.Count ?? 0) + (queue.outfits?.Count ?? 0);
            if (queue.pending != null)
                foreach (int count in queue.pending) units += count;
            return units;
        }

        static StorageQueue Prepare(BaseStock stock)
        {
            stock.EnsureSlots();
            var queue = stock.cargo ??= new StorageQueue();
            queue.items ??= new();
            queue.outfits ??= new();
            if (queue.pending?.Length != stock.quantities.Length)
                Array.Resize(ref queue.pending, stock.quantities.Length);
            return queue;
        }

        // Deposit creates rewards before the campaign knows which shelves are free.
        // Transfer just this delivery into the queue. The original copies still
        // supply the reward screen, even if they have to wait for a slot.
        public static void Settle(GearBag bag, RoundChest chest)
        {
            if (chest.delivered == null) return;
            var stock = bag.stock;
            var queue = Prepare(stock);
            if (chest.weapon != null && bag.items.Remove(chest.weapon)) queue.items.Add(chest.weapon);
            if (chest.module != null && bag.items.Remove(chest.module)) queue.items.Add(chest.module);
            var part = chest.piece;
            if (part != null) ParkArmor(stock, part);
            for (int i = 0; i < chest.delivered.Length; i++)
            {
                stock.quantities[i] -= chest.delivered[i];
                queue.pending[i] += chest.delivered[i];
            }
            chest.delivered = null;
            Release(bag);
        }

        static void ParkArmor(BaseStock stock, ArmorCopy part)
        {
            if (!stock.outfits.Remove(part)) return;
            stock.armorPieces[part.type * 6 + part.grade]--;
            stock.armor[part.grade]--;
            stock.cargo.outfits.Add(part);
        }

        internal sealed class Slot
        {
            internal GearCopy gear;
            internal ArmorCopy armor;
            internal int material = -1;
            internal string Name => gear?.id ?? armor?.Name ?? StockIcons.Name(material);
            internal Grade Grade => gear?.grade ?? (Grade)(armor?.grade ?? material / 8);
        }

        // Never offer a copy assigned to any class or parked preset.
        static bool Spare(GearBag bag, GearCopy item) => item != bag.Current && !item.mounted &&
            (item.mainMask | item.sideMask | item.moduleMask) == 0;

        internal static List<Slot> Options(GearBag bag, bool stored)
        {
            var result = new List<Slot>();
            var stock = bag.stock;
            foreach (var item in stored ? bag.items : stock.cargo.items)
                if (!stored || Spare(bag, item)) result.Add(new Slot { gear = item });
            foreach (var part in stored ? bag.Armor : stock.cargo.outfits)
                if (!stored || part.roles == 0) result.Add(new Slot { armor = part });
            if (stored)
                for (int i = 0; i < stock.quantities.Length; i++)
                    if (stock.quantities[i] > 0) result.Add(new Slot { material = i });
            return result;
        }

        internal static bool Exchange(GearBag bag, Slot incoming, Slot stored)
        {
            var stock = bag.stock;
            var queue = stock.cargo;
            if (incoming.gear != null ? !queue.items.Contains(incoming.gear) :
                incoming.armor == null || !queue.outfits.Contains(incoming.armor)) return false;
            if (stored.gear != null)
            {
                var active = bag.Current;
                if (!Spare(bag, stored.gear) || !bag.items.Remove(stored.gear)) return false;
                bag.active = bag.items.IndexOf(active);
                queue.items.Add(stored.gear);
            }
            else if (stored.armor != null)
            {
                if (stored.armor.roles != 0 || !bag.Armor.Contains(stored.armor)) return false;
                ParkArmor(stock, stored.armor);
            }
            else
            {
                int i = stored.material;
                if ((uint)i >= stock.quantities.Length || stock.quantities[i] <= 0) return false;
                int count = 1 + (stock.quantities[i] - 1) % Stack;
                stock.quantities[i] -= count;
                queue.pending[i] += count;
            }
            if (incoming.gear != null)
            {
                queue.items.Remove(incoming.gear);
                bag.items.Add(incoming.gear);
            }
            else
            {
                queue.outfits.Remove(incoming.armor);
                stock.AddPiece(incoming.armor);
            }
            return true;
        }

        public static void Release(GearBag bag) => Distribute(bag, Capacity(bag.stock));

        static void Distribute(GearBag bag, int capacity)
        {
            var stock = bag.stock;
            var queue = Prepare(stock);
            var shelf = stock.quantities;
            // Do not touch the gear or loadouts of legacy saves, even when they
            // exceed the backpack limit. Extra materials remain usable for building.
            int free = Math.Max(0, capacity - bag.items.Count - bag.Armor.Count);
            for (int i = 0; i < shelf.Length; i++)
            {
                int excess = Math.Max(0, shelf[i] - free * Stack);
                shelf[i] -= excess;
                queue.pending[i] += excess;
                free -= Stacks(shelf[i]);
            }

            // Alternate between the two queues so neither type can starve.
            int gear = 0, armor = 0;
            while (free > 0 && (gear < queue.items.Count || armor < queue.outfits.Count))
            {
                if (armor < queue.outfits.Count && (queue.armorNext || gear == queue.items.Count))
                {
                    stock.AddPiece(queue.outfits[armor++]);
                    queue.armorNext = false;
                }
                else
                {
                    bag.items.Add(queue.items[gear++]);
                    queue.armorNext = true;
                }
                free--;
            }
            queue.items.RemoveRange(0, gear);
            queue.outfits.RemoveRange(0, armor);

            // A partial stack of the same variant accepts deliveries even at capacity.
            for (int i = 0; i < shelf.Length; i++)
            {
                int before = Stacks(shelf[i]);
                int move = Math.Min(queue.pending[i], (before + free) * Stack - shelf[i]);
                shelf[i] += move;
                queue.pending[i] -= move;
                free -= Stacks(shelf[i]) - before;
            }
        }

        // Generic jobs consume the lowest grades first. Building quotes
        // supply an explicit recipe instead. Never substitute rarer items.
        public static bool Spend(BaseStock stock, int amount)
        {
            if (amount < 0 || amount > stock.TotalMaterials) return false;
            if (amount == 0) return true;
            var bill = new int[stock.materials.Length];
            for (int i = 0; i < bill.Length; i++)
            {
                bill[i] = Math.Min(amount, stock.materials[i]);
                amount -= bill[i];
            }
            return amount == 0 && SpendGrades(stock, bill);
        }

        internal static bool SpendGrades(BaseStock stock, int[] bill)
        {
            if (bill?.Length != 6 || stock?.materials?.Length != 6) return false;
            var queue = Prepare(stock);
            // Validate every grade and variant before touching any balances.
            // Include the queue to allow construction with a full backpack.
            for (int grade = 0; grade < bill.Length; grade++)
            {
                if (bill[grade] < 0 || bill[grade] > stock.materials[grade]) return false;
                long count = 0;
                int end = Math.Min(grade * 8 + 8, stock.quantities.Length);
                for (int i = grade * 8; i < end; i++)
                {
                    if (stock.quantities[i] < 0 || queue.pending[i] < 0) return false;
                    count += (long)stock.quantities[i] + queue.pending[i];
                }
                if (count != stock.materials[grade]) return false;
            }
            for (int grade = 0; grade < bill.Length; grade++)
            {
                int remaining = bill[grade];
                for (int i = grade * 8; remaining > 0; i++)
                {
                    int stored = Math.Min(remaining, stock.quantities[i]);
                    stock.quantities[i] -= stored;
                    remaining -= stored;
                    int incoming = Math.Min(remaining, queue.pending[i]);
                    queue.pending[i] -= incoming;
                    remaining -= incoming;
                }
                stock.materials[grade] -= bill[grade];
            }
            return true;
        }
    }
}
