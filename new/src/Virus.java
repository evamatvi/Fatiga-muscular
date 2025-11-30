/**
 * Virus
 * Modela un virus
 */
public abstract class Virus {
    /** Nom del virus */
    protected String nomVirus;

    /** Família a la qual pertany el virus */
    protected Familia familia;

    /** Tipus de material genètic (ADN o ARN) */
    protected String tipusMaterialGenetic;

    /** Probabilitat de desenvolupar la malaltia (entre 0 i 1) */
    protected double p_mal;

    /** Temps d’incubació en dies */
    protected double t_inc;

    /** Temps de latència en dies */
    protected double t_lat;

    /**Taxa de mortalitat (entre 0 i 1) */
    protected double p_mor;

    /**Durada mitjana del període de contagi en dies */
    protected double t_con;

    /**Taxa de contagi (entre 0 i 1) */
    protected double p_con;

    /**Durada del període d’immunitat en dies */
    protected double t_imm;
    /**
     * @ pre: - nomVirus, nomFamilia i tipusMaterialGenetic no poden ser nuls - 0 <= p_mal, p_mor, p_con <= 1.- t_inc, t_lat, t_con, t_imm >= 0 (positius o zero).nomVirus- t_lat <= t_inc
     * @ post: Crea un objecte Virus amb els valors indicats.
     */

    public Virus(String nomVirus, Familia nomFamilia, double p_mal,
                 double t_inc, double t_lat, double p_mor, double t_con, double p_con, double t_imm) {

        this.nomVirus = nomVirus;
        this.familia = nomFamilia;
        this.p_mal = p_mal;
        this.t_inc = t_inc;
        this.t_lat = t_lat;
        this.p_mor = p_mor;
        this.t_con = t_con;
        this.p_con = p_con;
        this.t_imm = t_imm;

    }

    /**
     * @ pre: - -
     * @ post: Tenim el nom del virus.
     */
    public String nom() {
        return this.nomVirus;
    }

    /**
     * @ pre: --
     * @ post: Tenim la probabilitat de la malaltia (entre 0 i 1)
     */
    public double malalt(){
        return p_mal;

    }

    /**
     * @ pre: --
     * @ post: Tenim la taxa de contagi (entre 0 i 1)
     */
    public double taxaContagi(){
        return p_con;
    }

    /**
     * /@ pre --
     * @ post: Tenim pMut2E directament de família
     */

    public double pMutEC() {
        return 0.0; // Valor per defecte si no és un virus ARN
    }


    public double taxaMortalitat(){
        return p_mor;
    }

    /**
     * /@ pre --
     * @ post: Tenim p_mor
     */

    /**
     * /@ pre --
     * @ post: Assignar pMut2 directament de família
     */
    public double pMut2E(){

        return familia.pMut2E();
    }

    /**
     *
     * @ pre: - -
     * @ post: Tenim el període d'immunitat en dies (t_imm)
     */
    public double immunitat() {
        return this.t_imm;
    }

    /**
     * @ pre: - -
     * @ post: Tenim el període d'incubació en dies
     */

    public double incubacio(){
        return t_inc;
    }
    /**
     * @ pre: - -
     * @ post: Tenim el període de latència en dies
     */
    public double latencia()  {
        return t_lat;
    }
    /**
     * @ pre: - -
     * @ post: Tenim la durada de contagi en dies
     */
    public double duracioContagi() {
        return t_con;
    }
    /**
     * @ pre: - -
     * @ post: Tenim la cadena de caràcters
     */
    @Override
    public String toString() {
        return "Virus{" +
                "nom='" + nomVirus + '\'' +
                ", família=" + familia.nom() +
                ", tipus='" + tipusMaterialGenetic + '\'' +
                ", p_mal=" + p_mal +
                ", t_inc=" + t_inc +
                ", t_lat=" + t_lat +
                ", p_mor=" + p_mor +
                ", t_con=" + t_con +
                ", p_con=" + p_con +
                ", t_imm=" + t_imm +
                ", p_mut2E=" + familia.pMut2E() +
                '}';

    }


    public Familia familia(){

    return familia;
        }
    }
