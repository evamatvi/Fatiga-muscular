import java.util.HashMap;
import java.util.Map;
import java.util.ArrayList;
import java.util.Iterator;

/**
 * @ class Simulació
 * @ brief Inicia la simulació
 * @ autor Eva
 */
public class Simulacio {
    private int diesTranscorreguts;
    private static Map <String, Regio> regions;
    private static Map<String, Virus > nomVirus;
    private Map<String, Map<Virus, Integer>> estatInicial;
    private Map<Virus, Integer> contagisAcumulats;
    private Map<Virus, Integer> mortsAcumulades;
    private boolean simulacioActiva;
    private int diaActual;
    private double malaltsAcumulats;
    private Dialeg dialeg;
    private Simulacio simulacio;

    /**
     * @ pre - -
     * @ post Crea una nova simulació
     */
    public Simulacio(){
        regions=new HashMap<>();
        nomVirus=new HashMap<>();
        estatInicial = new HashMap<>();
        contagisAcumulats = new HashMap<>();
        mortsAcumulades = new HashMap<>();
        diesTranscorreguts=0;
        diaActual=0;
        malaltsAcumulats=0;
        simulacioActiva=false;
    }
    /**
     * @pre V no és null
     * @post Si el virus no estava registrat, s'ha afegit
     */
    public void afegirVirus(Viruslectura v) {
        Virus nouVirus = null;

        if (v.tipus().equals("ADN")) {
            nouVirus = new VirusADN(
                    nouVirus.nom(), nouVirus.familia(), nouVirus.malalt(), nouVirus.incubacio(),
                    nouVirus.latencia(), nouVirus.duracioContagi(), nouVirus.immunitat(),
                    nouVirus.taxaMortalitat(), nouVirus.taxaContagi()
            );
        } else {
            nouVirus = new VirusARN(
                    nouVirus.nom(), nouVirus.familia(), nouVirus.malalt(), nouVirus.incubacio(),
                    nouVirus.latencia(), nouVirus.duracioContagi(), nouVirus.immunitat(),
                    nouVirus.taxaMortalitat(), nouVirus.taxaContagi(),
                    nouVirus.pMutEC()
            );
        }

        nomVirus.put(nouVirus.nom(), nouVirus);
    }



    /**
     * @ pre Regió és buida
     * @ post S'ha creat i registrat una nova instància amb el nom indicat i el nombre d'habitants especificat
     */
    public void afegirRegio(Regiolectura rLec) {
        // Comprovació de validesa dels arguments
        if (rLec == null) {
            throw new IllegalArgumentException("L'objecte Regiolectura no pot ser null.");
        }
        // Es transforma Regiolectura en Regio utilitzant Transformacions
        Regio rec = Transformacions.obtenirRegio(rLec);
        // Comprovem si la regió ja existeix
        if (!regions.containsKey(rec.Nom())) {
            regions.put(rec.Nom(), rec);

            // Inicialitzem el mapa d'estat per aquesta regió per associar virus amb el nombre d'infectats.
            estatInicial.put(rec.Nom(), new HashMap<Virus, Integer>());
        }
    }

    /*
    @ pre El virus és vàlid i existeix a una regió que pot estar afectada per aquest virus. El nombre d'afectats és més gran o igual que 0.
    @ post S'ha afegit a la regió corresponent.
    */

    public void afegirAfectacioRegio (Regio regio, Virus virus, int nombreAfectats){
        regio.afegirAfectacio(virus, nombreAfectats);
    }

    /**
     * @ pre La regió amb nom nomRegio existeix, i el virus amb nom nomVirus està actiu a la regió.
     * @ post S'ha aplicat l'afectació del virus indicat sobre la regió corresponent.
     *       Si la regió o el virus no existeixen, es mostra un missatge i no s’aplica cap afectació.
     */
    public void avancarDia(String nomRegio, String nomVirus) {
        Regio regio = coneixerRegio(nomRegio);
        if (regio == null) {
            System.out.println("Regió no trobada: " + nomRegio);
            return;
        }

        ArrayList<Virus> virusos = regio.afectacio();
        for (Virus v : virusos) {
            if (v.nom().equalsIgnoreCase(nomVirus)) {
                regio.afectarAmb(v);
                return;
            }
        }

        System.out.println("Virus no trobat a la regió: " + nomVirus);
    }


    /**
     * @ pre El nom no és null ni buit.
     * @ post Retorna l’objecte Regio associat al nom, o null si no existeix.
     */
    public Regio coneixerRegio(String nom) {
        return regions.get(nom);
    }

    /**
     * @ pre l'estat inicial de la simulació està apunt, ens trobem a l'estat inicial
     * @ post la simulació ha finalitzat
     */
    public void simular() {
        char segueix = 'S';

        while (segueix == 'S') {
            dialeg.entraCaracter("PREM UNA TECLA PER AVANÇAR DIA");
            simulaPasDia();


            dialeg.possibleConfinament(); 

            segueix = dialeg.entraCaracter("VOLS SEGUIR AMB LA SIMULACIÓ? (S/N): ");
        }
    }


    /**
     * @ pre La simulació està inicialitzada i conté almenys una regió amb estat definit.
     * @ post Avança un dia en la simulació per a totes les regions, actualitzant contagis, morts, curacions i estadístiques globals.
     */
    public void simulaPasDia() {
        for (Regio regio : regions.values()) {
            regio.actualitzarRegio(new ArrayList<>(nomVirus.values())); // o passar només els que calguin
        }

        diaActual++;
        diesTranscorreguts++;
    }



    /**
     * @ pre nomVirus no és null ni té cadena buida
     * @ post Retorna true si el mapa nomVirus té el virus amb el nom indicat i fals en cas contrari
     */
    public boolean cercaVirus (String nomVirus){
        return Simulacio.nomVirus.containsKey(nomVirus);
    }


    /**
     * @ pre La regió no està actualment en confinament dur
     * @ post S'aplica un confinament dur a la regió
    */
    public void confinamentDur(String nomRegio, double novaRatio) {
        Regio regio = coneixerRegio(nomRegio);
        if (regio != null) {
            regio.aplicarConfinamentDur(novaRatio);
        } else {
            System.out.println("Regió no trobada: " + nomRegio);
        }
    }    /**
     * @ pre Regioveina és el nom d'una regió veïna de la regió actual
     * @ post S'aplica un confinament tou entre la regió actual i la regió veina
     */
    public void confinamentTou(String nomRegio) {
        Regio regio = coneixerRegio(nomRegio);
        if (regio != null) {
            for (String veina : regio.veines()) {
                regio.aplicarConfinamentTou(veina);
            }
        } else {
            System.out.println("Regió no trobada: " + nomRegio);
        }
    }
    /**
     * @ pre La regió ha d'estar en esat de confinament dur (amb ràtio interna modificada i fronteres tancades)
     * @ post Es desfà un confinament dur on restaurem la ràtio interna original i les ràtios externes originals amb les regions veïnes
     */
    public void desconfinamentDur(String nomRegio) {
        Regio regio = coneixerRegio(nomRegio);
        if (regio != null) {
            regio.desferConfinamentDur();
        } else {
            System.out.println("Regió no trobada: " + nomRegio);
        }
    }    /**
     * @ pre regioveina és el nom d'una regió veïna amb la qual hi ha un confinament tou actiu
     * @ post es desfà el confinament tou entre la regió actual i la regió veina
     */
    public void desconfinamentTou(String nomRegio)  {
        Regio regio = coneixerRegio(nomRegio);
        for (String veina : regio.veines()) {
            regio.desferConfinamentTou(veina);
        }
    }


    /**
     * @ pre La simulació conté almenys una regió registrada
     * @ post Retorna un iterador amb els noms de totes les regions registrades a la simulació
     */
    public Iterator<String> nomRegions() {
        return regions.keySet().iterator();
    }

    /**
     * @ pre - -
     * @ post Retorna una llista de virus
     */

    public ArrayList<String> obtenirNomsVirusRegio(String nomRegio) {
        ArrayList<String> noms = new ArrayList<>();
        Regio regio = coneixerRegio(nomRegio);
        if (regio != null) {
            for (Virus v : regio.afectacio()) {
                noms.add(v.nom());
            }
        }
        return noms;
    }



















}

