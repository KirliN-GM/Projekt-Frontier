namespace Frontier.Campaign
{
// One profile per authored species. Toughness scales the prefab's hit points
// before sector difficulty. Cooldowns include the pre-strike warning.
internal readonly struct ColonyPatrol
{
    public readonly float radius,height,speed,range,damage,toughness,cooldown;

    ColonyPatrol(float radius,float height,float speed,float range,float damage,float toughness,float cooldown)
    {
        this.radius=radius;
        this.height=height;
        this.speed=speed;
        this.range=range;
        this.damage=damage;
        this.toughness=toughness;
        this.cooldown=cooldown;
    }

    // By landing zone: forward hunter, close guard, area controller.
    // Fast pursuit is paired with a smaller health pool. Heavy blows allow
    // a longer recovery after the impact than short snatches or bites.
    static readonly ColonyPatrol[,] breeds={
        {new(.54f,1.44f,4.81f,5.78f,13,1.36f,2.19f), // Nereida
         new(.65f,2.53f,3.59f,2.78f,17,2.38f,2.74f),
         new(.56f,1.99f,3.22f,12,15,1.57f,3.38f)},
        {new(.61f,1.92f,5.94f,8.15f,12,1.19f,2.47f), // Stratos
         new(.64f,2.55f,4.37f,2.45f,16,1.94f,2.06f),
         new(.63f,2.04f,2.63f,13.2f,19,2.33f,3.32f)},
        {new(.55f,1.53f,5.37f,2.32f,11,1.26f,1.84f), // Eden
         new(.71f,2.68f,3.33f,2.84f,22,2.72f,3.08f),
         new(.59f,2.12f,2.31f,11.8f,16,1.91f,3.64f)},
        {new(.59f,1.76f,5.12f,2.46f,16,1.51f,2.02f), // Borealis
         new(.67f,2.67f,3.52f,2.62f,21,2.48f,2.79f),
         new(.57f,2.18f,3.49f,14,18,1.64f,2.96f)},
        {new(.64f,1.57f,3.78f,6.43f,20,2.13f,3.07f), // Vulcan
         new(.75f,2.74f,2.93f,2.91f,28,2.89f,3.51f),
         new(.68f,2.34f,2.04f,12.7f,23,2.46f,4.21f)},
        {new(.57f,1.76f,6.11f,6.7f,14,1.17f,2.14f), // Helix
         new(.65f,2.52f,4.53f,2.63f,19,2.16f,2.36f),
         new(.65f,2.24f,3.78f,14.4f,22,1.88f,3.27f)},
        {new(.55f,1.46f,5.57f,2.22f,12,1.32f,1.87f), // Lumen
         new(.67f,2.48f,3.85f,2.76f,21,2.29f,2.59f),
         new(.63f,2.45f,2.54f,13.9f,25,2.01f,4.32f)},
        {new(.57f,1.92f,5.71f,8.01f,19,1.56f,2.55f), // Nexus
         new(.69f,2.72f,4.17f,2.95f,25,2.68f,2.83f),
         new(.67f,2.36f,3.24f,15.2f,23,2.26f,3.48f)}
    };

    public static ColonyPatrol Get(int map,int kind)=>breeds[map-3,kind];
}
}
