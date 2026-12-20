namespace Frontier.Campaign
{

using UnityEngine;

public class EnemySetup : MonoBehaviour
{
    void Start()
    {
        GameObject player = GameObject.FindGameObjectWithTag("Player");

        if (player == null)
        {
            Debug.LogError("EnemySetup: Player not found!");
            return;
        }

        PlayerHealth playerHealth = player.GetComponent<PlayerHealth>();

        if (playerHealth == null)
        {
            Debug.LogError("EnemySetup: PlayerHealth not found!");
            return;
        }

        EnemyMovement movement = GetComponent<EnemyMovement>();
        EnemyAttack attack = GetComponent<EnemyAttack>();

        if (movement != null)
        {
            movement.target = player.transform;
            movement.playerHealth = playerHealth;
        }

        if (attack != null)
        {
            attack.player = playerHealth;
        }
    }
}
}
