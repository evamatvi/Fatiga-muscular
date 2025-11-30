import java.util.HashMap;
import java.util.Map;
import java.util.ArrayList;
import java.util.List;

public class Regio {
    private String nomRegio;
    private int habitants;
    private double ratioInterna;
    private double ratioInternaOriginal;
    private Map<String, Double> ratiosExternes;
    private Map<String, Double> ratiosExternesOriginals;
    private boolean confinamentDur;
    private Map<String, Float> veines;

    // @ Pre: - - -
    // @ Post: Crea una instància de Regio buida.
    public Regio() {
        this.nomRegio = "";
        this.habitants = 0;
        this.ratioInterna = 0.0;
        this.veines = new HashMap<>();
    }

    // @ Pre: nomRegio no pot ser nul. Habitants i ratioInterna han de ser positius. Limits ha d’estar inicialitzat.
    // @ Post: Crea una instància de Regio amb els valors indicats.
    public Regio(String nomRegio, int habitants, double ratioInterna, Map<String, Float> veines) {
        if (nomRegio == null || habitants <= 0 || ratioInterna <= 0 || veines == null) {
            throw new IllegalArgumentException("Arguments no vàlids");
        }
        this.nomRegio = nomRegio;
        this.habitants = habitants;
        this.ratioInterna = ratioInterna;
        this.ratioInternaOriginal = ratioInterna;
        this.ratiosExternes = new HashMap<>();
        this.ratiosExternesOriginals = new HashMap<>();
        this.confinamentDur = false;
        this.veines = new HashMap<>(veines);
    }


    // @ Pre: - - -
    // @ Post: Tenim el nom de la regió.
    public String nom() {
        return nomRegio;
    }

    // @ Pre: - -
    // @ Post: retorna una llista de les regions veïnes
    public List<String> veines() {
        return new ArrayList<>(veines.keySet());
    }

    public void afegirVeina(String veina, double ratio) {
        ratiosExternes.put(veina, ratio);
        ratiosExternesOriginals.put(veina, ratio);
    }

    // @ Pre: - - -
    // @ Post: Tenim el nombre d’habitants de la regió.
    public int habitants() {
        return habitants;
    }

    // @ Pre: - - -
    // @ Post: Tenim el valor del ratio intern de la regió.
    public double ratioInterna() {
        return ratioInterna;
    }
    public void aplicarConfinamentDur(double novaRatioInterna) {
        if (!confinamentDur) {
            confinamentDur = true;
            ratioInterna = novaRatioInterna;

            // Desar i establir les ràtios externes a 0
            for (String veina : ratiosExternes.keySet()) {
                ratiosExternes.put(veina, 0.0);
            }
        }
    }

    public void desferConfinamentDur() {
        if (confinamentDur) {
            confinamentDur = false;
            ratioInterna = ratioInternaOriginal;

            // Restaurar les ràtios externes
            for (Map.Entry<String, Double> entry : ratiosExternesOriginals.entrySet()) {
                ratiosExternes.put(entry.getKey(), entry.getValue());
            }
        }
    }

    public void aplicarConfinamentTou(String veina) {
        if (ratiosExternes.containsKey(veina)) {
            ratiosExternesOriginals.put(veina, ratiosExternes.get(veina));
            ratiosExternes.put(veina, 0.0);
        }
    }

    public void desferConfinamentTou(String veina) {
        if (ratiosExternesOriginals.containsKey(veina)) {
            ratiosExternes.put(veina, ratiosExternesOriginals.get(veina));
        }
    }
}