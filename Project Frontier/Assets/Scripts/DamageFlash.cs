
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
