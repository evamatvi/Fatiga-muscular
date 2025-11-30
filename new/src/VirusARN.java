/**
 * @ class VirusADN
 * @ brief Herència de virus per representar virus ARN que poden mutar durant
 * la simulació.

 **/

public class VirusARN extends Virus {


    /**Probabilitat de mutació per error de còpia (valor entre 0 i 1)*/
    private double p_mutEC;

    /** Probabilitat de mutació per coincidència de dues espècies de virus (valor entre 0 i 1)*/
    private double p_mut2E;

    private double numMutacions = 0;

    private double tpc_max;

    public VirusARN(String nomVirus, Familia familia, double p_mal, double t_inc, double t_lat,
                    double t_con, double t_imm, double p_mor, double p_con, double p_mutEC) {

        // Crida al constructor de la classe base (Virus)
        super(nomVirus, familia, p_mal, t_inc, t_lat, p_mor, t_con, p_con, t_imm);

        // Validació dels valors específics de VirusARN
        if (p_mutEC < 0 || p_mutEC > 1) {
            throw new IllegalArgumentException("p_mutEC ha d'estar entre 0 i 1");
        }
        

        // Assignació dels atributs específics de VirusARN
        this.p_mutEC = p_mutEC;
    }

    
    ///@ pre:--
    ///@ post: Retorna el nombre de mutacions
    public double mutacions(){
        return this.numMutacions;
    }

    @Override
    ///@ pre:--
    ///@ post: Tenim la probabilitat per error de còpia per coincidència de 2 espècies diferents
    public double pMut2E(){
        return this.p_mut2E;
    }

    /// @ pre: p_mut2E ha d'estar entre 0 i 1
    /// @ post: Assigna una nova probabilitat de mutació per coincidència de 2 espècies de virus
    public void assignarPMut2E(double p_mut2E){
        if (p_mut2E >= 0 && p_mut2E <= 1) {
            this.p_mut2E = p_mut2E;
        }
    }
    /// @ Pre: - - -
    /// @ Post: Tenim una nova instància de VirusARN  generada per error de copia
    public void aplicarMutacioCopia() {
        numMutacions++;
        double variacio = tpc_max / 100.0; // Convertim el percentatge a decimal

        this.p_mal *= (1 + (Math.random() * (2 * variacio) - variacio));
        this.p_mor *= (1 + (Math.random() * (2 * variacio) - variacio));
        this.t_con *= (1 + (Math.random() * (2 * variacio) - variacio));
        this.p_con *= (1 + (Math.random() * (2 * variacio) - variacio));
    }

    /// @ Pre: altreVirus no pot ser nul i ha de ser de la mateixa família que aquest.
    /// @ Post: Genera un nom de la mutació en funció del tipus de mutació, si és per còpia o per coincidència.
    public String generarNomMutacio(Virus altreVirus) {

        // Mutació per error de còpia
        if (altreVirus == null) {
            return nomVirus + "_" + numMutacions;
        }

        // Mutació per coincidència de dos virus de la mateixa família
        return nomVirus + "_" + altreVirus.nomVirus + "_";
    }

    /// @ pre: - - -
    /// @ post: Tenim la probabilitat de mutació per error de còpia.
    public double pMutEC() {
        return this.p_mutEC;
    }

    /// @ pre: p_mutEC ha d’estar entre 0 i 1.
    /// @ post: Assigna una nova probabilitat de mutació per error de còpia.
    public void assignarPMutEC(double p_mutEC) {
        this.p_mutEC = p_mutEC;
    }
    /// @ pre: - - -
    /// @ post: Tenim una nova instància de VirusARN  generada per error de mutació de coincidència

    public Virus aplicarMutacioCoincidencia(Virus nomVirus, Virus altreVirus) {

        if (nomVirus.familia() != altreVirus.familia()) {
            throw new IllegalArgumentException(
                    "Els virus han de pertànyer a la mateixa família per produir mutació per coincidència."
            );
        }

        String nouNom = this.generarNomMutacio(altreVirus);

        // He possat com exemple la mitjana perquè encara no ens ha especificat això.
        double novaProbMal = (nomVirus.malalt() + altreVirus.malalt()) / 2.0;
        double novaPMutEC   = (nomVirus.pMutEC() + altreVirus.pMutEC()) / 2.0;
        double novaPMut2E   = (nomVirus.pMut2E() + altreVirus.pMut2E()) / 2.0;
        double nouTInc         = (nomVirus.incubacio() + altreVirus.incubacio()) / 2;
        double nouTLat         = (nomVirus.latencia() + altreVirus.latencia()) / 2;
        double novaPMor     = (nomVirus.p_mor + altreVirus.p_mor) / 2.0;
        double nouTCon         = (nomVirus.duracioContagi() + altreVirus.duracioContagi()) / 2;
        double novaTaxaCon  = (nomVirus.taxaContagi() + altreVirus.taxaContagi()) / 2.0;
        double nouTImm         = (nomVirus.immunitat() + altreVirus.immunitat()) / 2;
        // Creem la nova instància de VirusARN
        VirusARN virusMutat = new VirusARN(
                nouNom,
                this.familia,
                novaProbMal,
                nouTInc,
                nouTLat,
                novaPMor,
                nouTCon,
                novaTaxaCon,
                nouTImm,
                novaPMutEC

        );

        return virusMutat;
    }
    
    }
