namespace Frontier.Campaign
{
// Offsets are mono sample positions in the corresponding 16 kHz voice track.
// Each consecutive pair is a different response to the same action.
public sealed partial class PilotRadio
{
    static readonly Line[][] Lines =
    {
        new Line[] // Scout
        {
            // Jump
            new(0, 32269, "Punkt widokowy na pół sekundy.", "Half a second of sightseeing."),
            new(33549, 60986, "Z góry wszyscy są niżsi.", "Everyone looks short from up here."),
            // Dodge
            new(62266, 99835, "Pudło. I to bez lunety.", "Missed. Didn't even need a scope."),
            new(101115, 147473, "O włos. Na szczęście pod hełmem.", "That was a close shave. Good thing I wore a helmet."),
            // Reload
            new(148753, 189656, "Cisza. Ładuję argumenty.", "Quiet. Loading my arguments."),
            new(190936, 236553, "Naboje są. Gdzie się podział cel?", "Got rounds. Where's my target?"),
            // Gather
            new(237833, 289264, "Biorę na pamiątkę.", "A little souvenir.", 261304, "Zostaw coś dla archeologów.", "Leave something for the archaeologists."),
            new(290544, 324524, "Ślady prowadzą do mojej kieszeni.", "The trail leads right to my pocket."),
            // Operate
            new(325804, 373873, "Ktoś tu zostawił odciski. Moje.", "Found some fingerprints. Mine."),
            new(375153, 416376, "Czerwony guzik. Kuszące.", "A red button. Tempting."),
            // Wave
            new(417656, 448003, "Trochę przestrzeni, proszę.", "A little personal space, please."),
            new(449283, 473463, "To była cicha wersja.", "That was the quiet setting."),
            // Orb
            new(474743, 516966, "Leci paczka. Bez podpisu.", "Package inbound. No signature needed."),
            new(518246, 546843, "Mała kula, duże plany.", "Little orb, big plans."),
            // Special
            new(548123, 596686, "Baza, widać mnie?", "Base, can you see me?", 574528, "Tylko twoje rachunki.", "Just your expense reports."),
            new(597966, 643406, "Znikam. Gdyby szukał mnie szef.", "I'm gone. In case the boss asks."),
        },
        new Line[] // Assault
        {
            // Jump
            new(0, 23896, "Kto zamawiał desant?", "Who ordered a drop?"),
            new(25176, 69074, "Awans. I zaraz degradacja.", "Going up in the ranks. Briefly."),
            // Dodge
            new(70354, 103581, "To się nazywa taktyczny fikołek.", "That's a tactical somersault."),
            new(104861, 150632, "Kurz już starty. Kto teraz myje?", "Dusting's done. Who's mopping?"),
            // Reload
            new(151912, 202299, "Magazynek pusty. Ja też zgłodniałem.", "Empty mag. I'm hungry too."),
            new(203579, 268408, "Przerwa na doładowanie.", "Quick pit stop.", 229934, "Znowu? Dopiero był obiad.", "Again? We just had lunch."),
            // Gather
            new(269688, 316903, "Łup zabezpieczony. Paragonu brak.", "Loot secured. No receipt."),
            new(318183, 358697, "To nie bałagan. To zapasy.", "It's not clutter. It's supplies."),
            // Operate
            new(359977, 400579, "Działa bez kopania? Dziwne.", "Works without a kick? Weird."),
            new(401859, 448480, "Plan drugi. Naciskam wszystko.", "Plan B. Push everything."),
            // Wave
            new(449760, 470881, "Koniec przytulania!", "Hug time's over!"),
            new(472161, 507812, "Rozejść się, bo liczę do jednego!", "Back off! I'm counting to one!"),
            // Orb
            new(509092, 535245, "Przesyłka ekspresowa!", "Express delivery!"),
            new(536525, 575441, "Łap! Tylko nie odrzucaj.", "Catch! Just don't throw it back."),
            // Special
            new(576721, 635780, "Kto pierwszy, ten pisze raport!", "First one there writes the report!", 612853, "Nagle wszyscy zwolnili.", "Everyone just slowed down."),
            new(637060, 674803, "Kawa weszła. Teraz ja!", "Coffee kicked in. My turn!"),
        },
        new Line[] // Medic
        {
            // Jump
            new(0, 42750, "Sprawdzam odruchy. Własne.", "Testing reflexes. My own."),
            new(44030, 70586, "Kolana, mamy umowę.", "Knees, we had a deal."),
            // Dodge
            new(71866, 98516, "Zalecam unikać ołowiu.", "Avoid lead. Doctor's orders."),
            new(99796, 151148, "Gimnastyka zaliczona.", "Daily exercise done.", 125776, "Jeszcze dziewięć powtórzeń.", "Nine more reps."),
            // Reload
            new(152428, 179415, "Następna dawka w drodze.", "Next dose on the way."),
            new(180695, 203684, "Uzupełniam receptę.", "Refilling a prescription."),
            // Gather
            new(204964, 247033, "Próbka pobrana. To się rusza?", "Sample collected. Is it moving?"),
            new(248313, 291649, "Do woreczka. Nie do kanapek.", "Bag it. Not with the sandwiches."),
            // Operate
            new(292929, 331284, "Puls jest. Chyba mój.", "There's a pulse. Probably mine."),
            new(332564, 386906, "Proszę oddychać. Tak, do maszyny mówię.", "Keep breathing. Yes, I mean the machine."),
            // Wave
            new(388186, 416571, "Proszę zachować odstęp!", "Please keep your distance!"),
            new(417851, 452849, "Bez kolejki tylko nagłe przypadki!", "Only emergencies skip the line!"),
            // Orb
            new(454129, 481614, "Uwaga, może szczypać!", "Heads up. This may sting!"),
            new(482894, 505857, "Dawka jednorazowa.", "Single dose only."),
            // Special
            new(507137, 571333, "Kto potrzebuje lekarza?", "Who needs a doctor?", 533659, "Księgowy. Widział koszty.", "Accounting. They saw the bill."),
            new(572613, 618990, "Leczenie grupowe. Bez zapisów!", "Group therapy. Walk-ins welcome!"),
        },
        new Line[] // Technician
        {
            // Jump
            new(0, 47057, "Grawitacja działa. Sprawdzone.", "Gravity works. Confirmed."),
            new(48337, 101726, "Test zawieszenia.", "Suspension test.", 69724, "Gwarancja nie obejmuje pilota.", "Pilot not covered by warranty."),
            // Dodge
            new(103006, 128643, "Kalibracja błędnika.", "Calibrating my inner ear."),
            new(129923, 160408, "Tak się resetuje kręgosłup.", "That's how you reset your spine."),
            // Reload
            new(161688, 186734, "Wymiana części w locie.", "Swapping parts on the fly."),
            new(188014, 227621, "Klik. To był dobry klik.", "Click. That was a good click."),
            // Gather
            new(228901, 258955, "O, pasuje do wszystkiego!", "Oh, a universal spare!"),
            new(260235, 301888, "Ktoś to wyrzucił? Amator.", "Someone threw this out? Amateur."),
            // Operate
            new(303168, 369168, "Zostały dwie śrubki.", "Two screws left over.", 329246, "Czyli postęp. Wczoraj trzy.", "Progress. Yesterday it was three."),
            new(370448, 412504, "Hasło? Znowu cztery zera.", "Password? Four zeros again."),
            // Wave
            new(413784, 448441, "Sprzątanie sprężonym powietrzem!", "Compressed air cleaning!"),
            new(449721, 476764, "Wentylacja na maksimum!", "Ventilation to maximum!"),
            // Orb
            new(478044, 502072, "To jest wersja próbna!", "This is the trial version!"),
            new(503352, 547078, "Nie dotykać. Pod napięciem.", "Do not touch. Live circuit."),
            // Special
            new(548358, 583912, "Dronie, dziś ty robisz nadgodziny.", "Drone, you're working overtime today."),
            new(585192, 611191, "Mój stażysta już leci.", "My intern's on the way."),
        },
        new Line[] // Heavy
        {
            // Jump
            new(0, 57539, "Baza, jestem w powietrzu!", "Base, I'm airborne!", 34411, "Podłoga prosi o azyl.", "The floor wants asylum."),
            new(58819, 82224, "Teraz będzie krater.", "That's going to leave a crater."),
            // Dodge
            new(83504, 123326, "Kto powiedział, że nie umiem tańczyć?", "Who says I can't dance?"),
            new(124606, 171586, "Pancerz okrągły. To pomaga.", "Round armor. It helps."),
            // Reload
            new(172866, 218489, "Ładuję. Kto potrzyma taśmę?", "Reloading. Hold my ammo belt."),
            new(219769, 273994, "To już ostatnia skrzynka?", "Was that the last crate?", 250990, "Na tę minutę, tak.", "For this minute, yes."),
            // Gather
            new(275274, 307490, "W sam raz do małej kieszonki.", "Just right for my little pocket."),
            new(308770, 356655, "Ważne, że lekkie. Dla mnie.", "Good thing it's light. For me."),
            // Operate
            new(357935, 404180, "Delikatnie. Jednym palcem.", "Gently. Just one finger."),
            new(405460, 436541, "Tym razem nic nie urwałem.", "Nothing came off this time."),
            // Wave
            new(437821, 477219, "Z drogi, hamulce są w serwisie!", "Move! My brakes are in the shop!"),
            new(478499, 505617, "Proszę odsunąć ścianę!", "Please move that wall!"),
            // Orb
            new(506897, 555022, "Więcej mocy? To da się zrobić.", "More power? Can do."),
            new(556302, 574910, "Cicho już było!", "Quiet time's over!"),
        },
    };
}
}
