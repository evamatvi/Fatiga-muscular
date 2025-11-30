 /**
 * @ class VirusADN
 * @ brief Herència de virus per representar un virus ADN sense mutació.
 * @ details
 *
 * @ author
 *
 **/

public class VirusADN extends Virus {

    /// @ Pre: nomVirus, no poden ser nul. P_mal, p_mor, p_con han d’estar
    /// entre 0 i 1. T_inc, t_lat, t_con, t_imm han de ser positius, i t_lat
    /// inferior o igual que t_inc.
    /// @ Post: Crea un objecte VirusADN amb els valors indicats.
    public VirusADN(String nomVirus, Familia familia, double p_mal, double t_inc,
                    double t_lat, double t_con, double t_imm, double p_mor, double p_con) {

        super(nomVirus, familia, p_mal, t_inc, t_lat, p_mor, t_con, p_con, t_imm);
    }

    /// @ Pre: cert
    /// @ Post: retorna 0 perquè aquest virus no té aquesta mutació
    public double P_mut2E(){
        throw new UnsupportedOperationException("Els virus ADN no muten.");
    }
}




