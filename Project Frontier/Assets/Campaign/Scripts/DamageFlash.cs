namespace Frontier.Campaign
{

using UnityEngine;
using System.Collections;

public class DamageFlash : MonoBehaviour
{
    public Renderer[] renderers;
    public Color damageColor = Color.red;
    public float flashDuration = 0.15f;

    private Color[][] originalColors;
    private Coroutine flashCoroutine;

    void Awake()
    {
        if (renderers == null || renderers.Length == 0)
        {
            // Hangar pilots own their animated suit materials. Accessing
            // Renderer.materials here or on a hit silently clones their
            // material, freezing the live charge, vent and damage effects.
            if (GetComponentInChildren<ScoutMotion>(true))
            {
                renderers = System.Array.Empty<Renderer>();
                return;
            }
            renderers = GetComponentsInChildren<Renderer>();
        }

        originalColors = new Color[renderers.Length][];

        for (int i = 0; i < renderers.Length; i++)
        {
            if (renderers[i] == null)
                continue;

            Material[] materials = renderers[i].materials;

            originalColors[i] = new Color[materials.Length];

            for (int j = 0; j < materials.Length; j++)
            {
                originalColors[i][j] = materials[j].color;
            }
        }
    }

    public void PlayDamageFlash()
    {
        // Frontier replaces the prefab capsule with a shader-animated skin.
        // Avoid reinstancing hidden materials for every pulse in a burst.
        bool visible = false;
        if (renderers == null) return;
        foreach (var target in renderers)
        {
            if (!target || !target.enabled || !target.gameObject.activeInHierarchy) continue;
            visible = true;
            break;
        }
        if (!visible) return;

        if (flashCoroutine != null)
        {
            StopCoroutine(flashCoroutine);
        }

        flashCoroutine = StartCoroutine(DamageFlashEffect());
    }

    IEnumerator DamageFlashEffect()
    {
        for (int i = 0; i < renderers.Length; i++)
        {
            if (renderers[i] == null || originalColors[i] == null)
                continue;

            Material[] materials = renderers[i].materials;

            for (int j = 0; j < materials.Length; j++)
            {
                materials[j].color = damageColor;
            }
        }

        yield return new WaitForSeconds(flashDuration);

        RestoreOriginalColors();

        flashCoroutine = null;
    }

    void RestoreOriginalColors()
    {
        for (int i = 0; i < renderers.Length; i++)
        {
            if (renderers[i] == null || originalColors[i] == null)
                continue;

            Material[] materials = renderers[i].materials;

            for (int j = 0; j < materials.Length; j++)
            {
                materials[j].color = originalColors[i][j];
            }
        }
    }
}
}
